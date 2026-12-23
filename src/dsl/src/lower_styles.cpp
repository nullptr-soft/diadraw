// The lowering of a text (lowering.hpp), phase by phase. Styles and themes: `style` blocks, theme
// definitions and declarations, and the checks on their keys and values.

#include "lowering.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/dsl/print.hpp"

namespace dd::dsl::lowering {

namespace {

    bool is_number_text(std::string_view v)
    {
        std::size_t i = !v.empty() && v[0] == '-' ? 1 : 0;
        std::size_t digits = 0;
        while (i < v.size() && ((v[i] >= '0' && v[i] <= '9') || v[i] == '.')) {
            ++i, ++digits;
        }
        return digits > 0 && i == v.size();
    }

} // namespace

bool Lowering::declared_theme(std::string_view name) const
{
    return std::any_of(result_.model.themes.begin(), result_.model.themes.end(),
        [&](const ThemeDef& t) { return t.name == name; });
}

bool Lowering::library_has(
    std::string_view alias, std::string_view section, std::string_view name) const
{
    const Json* manifest = known_manifest(alias);
    if (!manifest) {
        return true;
    }
    const Json* entries = manifest->get(section);
    const Json* entry = entries && entries->is_object() ? entries->get(name) : nullptr;
    return entry && entry->is_object();
}

void Lowering::report_not_in_library(
    const Node& clause, std::string_view what, std::string_view section)
{
    const Node* at = clause.child(NodeType::QualifiedName);
    if (!at) {
        return;
    }
    const std::string value = written(*at);
    const auto dot = value.find(':');
    if (dot == std::string::npos || !result_.source_map.libraries.count(value.substr(0, dot))
        || !known_manifest(value.substr(0, dot))
        || library_has(value.substr(0, dot), section, value.substr(dot + 1))) {
        return;
    }
    report(Severity::Warning, span(*at),
        "No " + std::string(what) + " \"" + value + "\" in its library");
}

bool Lowering::check_theme_ref(const std::string& value, Span at)
{
    if (find_theme(value) || declared_theme(value)) {
        return true;
    }
    auto dot = value.find(':');
    if (dot != std::string::npos && result_.source_map.libraries.count(value.substr(0, dot))) {
        return library_has(value.substr(0, dot), "themes", value.substr(dot + 1));
    }
    std::string known;
    for (const auto& n : theme_names()) {
        known += (known.empty() ? "" : ", ") + n;
    }
    for (const auto& t : result_.model.themes) {
        known += ", " + t.name;
    }
    report(Severity::Warning, at, "Unknown theme \"" + value + "\" (themes: " + known + ")");
    return false;
}

std::optional<std::string> Lowering::theme_name(const Node& node, bool& known)
{
    auto path = qualified(node.child(NodeType::QualifiedName));
    if (!path || path->empty()) {
        return std::nullopt;
    }
    std::string value = written(*node.child(NodeType::QualifiedName));
    known = check_theme_ref(value, span(*node.child(NodeType::QualifiedName)));
    return value;
}

std::optional<std::string> Lowering::notation_name(const Node& node, bool& known)
{
    const Node* at = node.child(NodeType::QualifiedName);
    auto path = qualified(at);
    if (!path || path->empty()) {
        return std::nullopt;
    }
    std::string value = written(*at);
    if (path->size() != 2) {
        // Suggest the document's own alias when it uses one library.
        const auto& uses = result_.source_map.libraries;
        std::string example
            = uses.size() == 1 ? uses.begin()->first + ':' + path->back() : "er:chen";
        report(Severity::Error, span(*at),
            "A notation is a library's: write alias:name, such as " + example + ", for \""
                + std::string(text(*at)) + "\"");
        return std::nullopt;
    }
    known = result_.source_map.libraries.count(path->front()) > 0;
    if (known) {
        known = library_has(path->front(), "notations", path->back());
    } else {
        report(Severity::Warning, span(*at),
            "No library is used as \"" + path->front() + "\"; add `use` for it");
    }
    return value;
}

Style Lowering::block_values(const Node& body, const std::vector<std::string>& keys,
    std::string_view what, std::initializer_list<std::string_view> reported)
{
    check_repeated_keys(body, reported);
    Style out;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        auto value = decl_value(*decl);
        if (!key || !value) {
            continue;
        }
        std::string k(text(*key));
        if (std::ranges::find(reported, k) != reported.end()) {
            continue; // an error already
        }
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
            std::string message = "Unknown " + std::string(what) + " key \"" + k + "\"";
            const auto& style_keys = element_style_keys();
            if (auto near = closest(k, keys)) {
                message += "; did you mean " + *near + "?";
            } else if (what == "theme" && std::ranges::find(style_keys, k) != style_keys.end()) {
                message
                    += ": a theme colours elements with a rule, such as style * { " + k + " … }";
            }
            report(Severity::Warning, span(*key), message);
        }
        out.set(std::move(k), std::move(*value));
    }
    return out;
}

const std::optional<std::string>& Lowering::near_style_key(
    const std::string& key, const std::vector<std::string>& known)
{
    auto it = near_style_key_.find(key);
    if (it == near_style_key_.end()) {
        it = near_style_key_.emplace(key, closest(key, known)).first;
    }
    return it->second;
}

bool Lowering::check_style_entry(const std::string& key, const std::string& value, Span at)
{
    static const std::vector<std::string> known = [] {
        std::vector<std::string> keys = element_style_keys();
        for (const auto& k : relationship_style_keys()) {
            if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
                keys.push_back(k);
            }
        }
        return keys;
    }();
    static const std::unordered_set<std::string_view> lookup(known.begin(), known.end());
    if (!lookup.contains(key)) {
        if (auto synonym = style_key_synonym(key)) {
            report(Severity::Warning, at,
                "Unknown style key \"" + key + "\": the key is " + std::string(*synonym));
        } else if (const auto& near = near_style_key(key, known)) {
            report(Severity::Warning, at,
                "Unknown style key \"" + key + "\"; did you mean " + *near + "?");
        }
        return true;
    }
    if (key == "side" && value != "north" && value != "south" && value != "east"
        && value != "west") {
        report(Severity::Warning, at,
            "A port's side is north, south, east or west, not \"" + value + "\"");
        return false;
    }
    if (key == "edgeStyle" && !value.empty() && !known_edge_style(value)) {
        report(Severity::Warning, at,
            "A line's edgeStyle is none (straight), perpendicular (straight, with square ends) or "
            "orthogonalEdgeStyle (right angles), not \""
                + value + "\"");
        return false;
    }
    if (value.empty() || !numeric_style_key(key) || is_number_text(value)) {
        return true;
    }
    if (boolean_style_key(key)) {
        if (value == "true" || value == "false") {
            return true;
        }
        report(Severity::Warning, at,
            "\"" + key + "\" is on or off: write true or false, not \"" + value + "\"");
    } else if (key == "fontStyle") {
        report(Severity::Warning, at,
            "fontStyle takes a number, not \"" + value
                + "\": 1 bold, 2 italic, 4 underline, 8 strike-through, added up (or bold true, "
                  "italic true)");
    } else {
        report(Severity::Warning, at, "\"" + key + "\" takes a number, not \"" + value + "\"");
    }
    return false;
}

bool Lowering::check_block_entry(
    const std::string& key, const std::string& value, Span at, const Node& decl)
{
    if (key == "text") {
        report(Severity::Warning, at, "Unknown style key \"text\": the key is fontColor");
        return true;
    }
    if (boolean_style_key(key) && !decl.child(NodeType::Identifier)) {
        // A block is written by hand or by the printer, which writes true and false; only an
        // imported item's inline style keeps draw.io's 1 and 0.
        report(Severity::Warning, at,
            "\"" + key + "\" is on or off: write "
                + (value == "1"        ? "true"
                        : value == "0" ? "false"
                                       : "true or false")
                + ", not " + std::string(text(*decl.last_child())));
        return false;
    }
    return check_style_entry(key, value, at);
}

Style Lowering::inline_style(const Node& literal)
{
    std::string_view written = text(literal);
    Style out = parse_style_text(unquote(written));
    for (const auto& [key, value] : out) {
        // The key where it is written, when it can be found there; else the whole string.
        Span at = span(literal);
        for (std::size_t pos = written.find(key); pos != std::string_view::npos;
            pos = written.find(key, pos + 1)) {
            char before = pos > 0 ? written[pos - 1] : '"';
            if ((before == '"' || before == ';') && !key.empty()) {
                at = { literal.from + static_cast<std::uint32_t>(pos),
                    literal.from + static_cast<std::uint32_t>(pos + key.size()) };
                break;
            }
        }
        check_style_entry(key, value, at);
    }
    return out;
}

bool Lowering::split_font_style(std::string_view value, Style& look)
{
    long bits = 0;
    const char* const end = value.data() + value.size();
    const auto [ptr, ec] = std::from_chars(value.data(), end, bits);
    if (ec != std::errc { } || ptr != end || bits < 0) {
        return false;
    }
    if (bits & 1) {
        look.set("bold", "1");
    }
    if (bits & 2) {
        look.set("italic", "1");
    }
    if (bits == 0 || (bits & ~3L)) {
        look.set("fontStyle", std::to_string(bits & ~3L));
    }
    return true;
}

Style Lowering::suggested_look(std::string_view text, std::vector<std::string>* left_out)
{
    Style look;
    auto leave = [&](std::string_view part) {
        if (left_out) {
            left_out->emplace_back(part);
        }
    };
    auto drawn = [](std::string_view key) {
        const auto& nodes = element_style_keys();
        const auto& lines = relationship_style_keys();
        return std::find(nodes.begin(), nodes.end(), key) != nodes.end()
            || std::find(lines.begin(), lines.end(), key) != lines.end();
    };
    auto set_shape = [&](std::string_view part, std::string_view name) {
        if (is_base_shape(name) && !look.find("shape")) {
            look.set("shape", std::string(name));
        } else {
            leave(part);
        }
    };
    std::size_t start = 0;
    while (start <= text.size()) {
        auto end = text.find(';', start);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        const auto part = trim(text.substr(start, end - start));
        start = end + 1;
        if (part.empty()) {
            continue;
        }
        auto at = part.find('=');
        if (at == std::string_view::npos) {
            at = part.find(':');
        }
        if (at == std::string_view::npos) {
            if (boolean_style_key(part)) {
                look.set(std::string(part), "true");
            } else if (is_base_shape(part)) {
                set_shape(part, part);
            } else {
                leave(part);
            }
            continue;
        }
        std::string key(trim(part.substr(0, at)));
        const auto value = trim(part.substr(at + 1));
        if (key.empty() || value.empty() || !is_identifier(key)) {
            leave(part);
            continue;
        }
        if (key == "fillColor") {
            key = "fill";
        }
        if (key == "strokeColor") {
            key = "stroke";
        }
        if (key == "shape") {
            set_shape(part, value);
        } else if (left_out && !drawn(key)) {
            leave(key); // draw.io's own (`html`) do nothing in a block
        } else {
            look.set(std::move(key), style_truth(std::string(value)));
        }
    }
    return look;
}

void Lowering::keep_keys(Style& look, const std::vector<std::string>& keys)
{
    std::vector<std::string> gone;
    for (const auto& [k, _] : look) {
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
            gone.push_back(k);
        }
    }
    for (const auto& k : gone) {
        look.erase(k);
    }
}

void Lowering::look_string_on_decoration(
    const Node& clause, const Node& literal, const std::vector<std::string>& keys, bool legend)
{
    Style look;
    for (const auto& [k, v] : suggested_look(unquote(text(literal)))) {
        // Only what a decoration draws.
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
            continue;
        }
        if (k != "fontStyle" || !split_font_style(v, look)) {
            look.set(k, v);
        }
    }
    // fontStyle's bits come out as `bold` and `italic`; a legend draws no bold, and of a
    // fontStyle only its italic.
    keep_keys(look, keys);
    if (legend) {
        look.erase("fontStyle");
    }
    if (look.empty()) {
        report(Severity::Error, span(clause),
            "A decoration's look is a block of style keys, and this one sets none it draws: delete "
            "the style string");
        return;
    }
    report(Severity::Error, span(clause),
        "A decoration's look is a block of style keys: write `{ " + print_style_entries(look)
            + " }`");
}

void Lowering::looks_on_declaration(const Node& first, const std::string& id,
    const std::optional<std::string>& shape, const Node* style)
{
    std::string rule = "style " + id + " {";
    if (shape) {
        rule += " shape " + *shape;
    }
    std::vector<std::string> left_out;
    if (style) {
        for (const auto& [k, v] : suggested_look(unquote(text(*style)), &left_out)) {
            if (k != "shape") {
                rule += " " + print_style_entry(k, v);
            } else if (!shape) {
                // A shape clause written as well wins, as it is already in the rule.
                rule += " shape " + v;
            }
        }
    }
    rule += " }";
    std::string message
        = "A look goes in a style rule, not on the declaration: write `" + rule + "`";
    if (!left_out.empty()) {
        message += "; DiaDraw draws nothing for " + join(left_out, ", ") + ", so the rule leaves "
            + (left_out.size() == 1 ? "it" : "them") + " out";
    }
    // Once, on the first of them.
    report(Severity::Error, span(first), message);
}

void Lowering::check_repeated(const Node& clause, NodeTypeSet& seen, NodeType as)
{
    auto type = static_cast<std::size_t>(as);
    if (seen.test(type)) {
        report(Severity::Warning, span(clause),
            "`" + std::string(text(*clause.first_child()))
                + "` is already set here; the last one wins");
    } else {
        seen.set(type);
    }
}

void Lowering::check_repeated_keys(const Node& body, std::initializer_list<std::string_view> skip)
{
    std::vector<std::string_view> seen; // a block sets a few keys
    for (const auto& decl : body.children) {
        if (decl.type != NodeType::StyleDecl) {
            continue;
        }
        const Node* key = decl.child(NodeType::Name);
        if (!key || !decl_value(decl)) {
            continue;
        }
        const std::string_view k = text(*key);
        if (std::ranges::find(skip, k) != skip.end()) {
            continue;
        }
        if (std::ranges::find(seen, k) != seen.end()) {
            report(Severity::Warning, span(decl),
                "`" + std::string(k) + "` is already set in this block; the last one wins");
        } else {
            seen.push_back(k);
        }
    }
}

bool Lowering::key_wins(BlockKeys& keys, const std::string& key, bool taken, const Node& decl)
{
    auto it = std::ranges::find(keys, key, &BlockKeys::value_type::first);
    if (it == keys.end()) {
        keys.emplace_back(key, taken);
        return true;
    }
    const bool wins = taken || !it->second;
    report(Severity::Warning, span(decl),
        "`" + key + "` is already set in this block"
            + (wins ? "; the last one wins" : " above; remove one"));
    if (wins) {
        it->second = taken;
    }
    return wins;
}

std::vector<EntrySource> Lowering::entries(const Node& body)
{
    std::vector<EntrySource> out;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        if (!key || !decl_value(*decl)) {
            continue;
        }
        out.push_back({ std::string(text(*key)), span(*decl) });
    }
    return out;
}

std::optional<std::string> Lowering::decl_value(const Node& decl)
{
    const Node* str = decl.child(NodeType::String);
    const Node* number = decl.child(NodeType::Number);
    const Node* word = decl.child(NodeType::Identifier);
    if (str) {
        return unquote(text(*str));
    }
    if (number) {
        return std::string(text(*number));
    }
    if (word) {
        return text(*word) == "true" ? "1"
            : text(*word) == "false" ? "0"
                                     : std::string(text(*word));
    }
    if (const Node* name = decl.child(NodeType::QualifiedName)) {
        return written(*name);
    }
    return std::nullopt;
}

void Lowering::theme_def(const Node& node)
{
    const Node* name_node = node.child(NodeType::Name);
    const Node* body = node.child(NodeType::ThemeBody);
    if (!name_node || !body) {
        return;
    }
    ThemeDef def;
    def.name = std::string(text(*name_node));
    if (find_theme(def.name)) {
        report(Severity::Error, span(*name_node),
            "\"" + def.name + "\" is a built-in theme; give yours another name");
        return;
    }
    if (declared_theme(def.name)) {
        report(Severity::Error, span(*name_node), "Theme \"" + def.name + "\" is already declared");
        return;
    }
    ThemeSource src;
    src.decl = span(node);
    src.name = span(*name_node);
    src.body = span(*body);
    src.entries = entries(*body);
    if (const Node* base = node.child(NodeType::ThemeBase)) {
        src.base = span(*base);
        if (auto path = qualified(base->child(NodeType::QualifiedName)); path && !path->empty()) {
            def.base = written(*base->child(NodeType::QualifiedName));
        }
    }
    // The keys a theme no longer takes, with the rule that says it now.
    for (const Node* decl : body->all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        if (!key) {
            continue;
        }
        const std::string_view k = text(*key);
        if (k == "edge" || k == "edgeText") {
            report(Severity::Error, span(*key),
                "A theme colours lines with a rule: write `style relationship { "
                    + std::string(k == "edge" ? "stroke" : "fontColor") + " … }`");
        }
    }
    def.values = block_values(*body, theme_keys(), "theme", { "edge", "edgeText" });
    for (const auto& child : body->children) {
        if (child.type == NodeType::ThemeNode) {
            // The old spelling of a rule.
            const Node* kind = child.child(NodeType::Name);
            if (!kind) {
                continue;
            }
            const std::string_view k = text(*kind);
            const std::string selector = k == "default" ? "*"
                : k == "external"                       ? "tag \"external\""
                                                        : std::string(k);
            report(Severity::Error, span(*kind),
                "A theme's look for a kind is a style rule: write `style " + selector + " { … }`");
            continue;
        }
        if (child.type != NodeType::StyleBlock) {
            continue;
        }
        const Node* selector = child.child(NodeType::StyleSelector);
        const Node* block = child.child(NodeType::StyleBody);
        if (!selector || !block) {
            continue;
        }
        def.rules.push_back(style_rule(*selector, *block, true));
        if (const Node* kind = selector->child(NodeType::ElementKind)) {
            theme_selector_kinds_.push_back({ kind, def.rules.back().target });
        }
        src.rules.push_back(style_source(child, *selector, *block));
    }
    model().themes.push_back(std::move(def));
    result_.source_map.themes.push_back(std::move(src));
}

void Lowering::theme_cycles()
{
    const auto& themes = result_.model.themes;
    for (std::size_t i = 0; i < themes.size(); ++i) {
        const ThemeDef& t = themes[i];
        if (!t.base) {
            continue;
        }
        const Node* base_node = nullptr;
        walk(result_.tree.root, [&](const Node& n) {
            if (base_node) {
                return false;
            }
            if (n.type == NodeType::ThemeBase && n.from >= result_.source_map.themes[i].decl.from
                && n.to <= result_.source_map.themes[i].decl.to) {
                base_node = &n;
            }
            return true;
        });
        Span at = base_node ? span(*base_node) : result_.source_map.themes[i].name;
        check_theme_ref(*t.base, at);
        std::string current = *t.base;
        for (int step = 0; step <= static_cast<int>(themes.size()); ++step) {
            if (current == t.name) {
                report(Severity::Error, at, "Theme \"" + t.name + "\" extends itself");
                break;
            }
            auto next = std::find_if(
                themes.begin(), themes.end(), [&](const ThemeDef& d) { return d.name == current; });
            if (next == themes.end() || !next->base) {
                break;
            }
            current = *next->base;
        }
    }
}

void Lowering::theme_decl(const Node& node)
{
    bool known = false;
    auto name = theme_name(node, known);
    if (!name) {
        return;
    }
    // The last theme the document knows wins (a later unknown one does not replace it).
    const bool wins = known || !theme_known_;
    if (result_.source_map.theme) {
        report(Severity::Warning, span(node),
            wins ? "The theme is already set; the last `theme` wins"
                 : "The theme is already set above; remove one");
    }
    // The one that does not count: a library's theme the library does not have says so here.
    if (const Node* lost = wins ? theme_clause_ : &node) {
        report_not_in_library(*lost, "theme", "themes");
    }
    if (!wins) {
        return;
    }
    theme_clause_ = &node;
    model().theme = std::move(name);
    result_.source_map.theme = span(node);
    theme_known_ = known;
}

void Lowering::style_block(const Node& node)
{
    const Node* selector = node.child(NodeType::StyleSelector);
    const Node* body = node.child(NodeType::StyleBody);
    if (!selector || !body) {
        return;
    }
    StyleRule rule = style_rule(*selector, *body, false);
    if (const Node* kind = selector->child(NodeType::ElementKind)) {
        (rule.target == StyleTarget::Relationships ? relationship_selector_kinds_ : selector_kinds_)
            .push_back(kind);
    }
    model().styles.push_back(std::move(rule));
    result_.source_map.styles.push_back(style_source(node, *selector, *body));
}

StyleSource Lowering::style_source(const Node& node, const Node& selector, const Node& body)
{
    const Node* kind = selector.child(NodeType::ElementKind);
    return { span(node), span(selector), span(body), entries(body),
        kind ? std::optional(span(*kind)) : std::nullopt };
}

StyleRule Lowering::style_rule(const Node& selector, const Node& body, bool in_theme)
{
    StyleRule rule;
    if (selector.child(NodeType::Keyword)) {
        rule.target = StyleTarget::Relationships;
    }
    if (const Node* kind = selector.child(NodeType::ElementKind)) {
        rule.kind = kind_text(*kind);
    }
    if (const Node* tag = selector.child(NodeType::Tag)) {
        if (const Node* value = tag->child(NodeType::String)) {
            rule.tag = unquote(text(*value));
        }
    }
    BlockKeys said_keys;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        if (!key) {
            continue;
        }
        std::string value;
        const Node* str = decl->child(NodeType::String);
        const Node* number = decl->child(NodeType::Number);
        const Node* word = decl->child(NodeType::Identifier);
        const Node* dotted = decl->child(NodeType::QualifiedName);
        if (str) {
            value = unquote(text(*str));
        } else if (number) {
            value = std::string(text(*number));
        } else if (word) {
            value = std::string(text(*word));
        } else if (dotted) {
            value = text(*key) == "shape" ? written(*dotted) : std::string(text(*dotted));
        } else {
            continue;
        }
        std::string k(text(*key));
        bool taken = true;
        if (k == "shape" && in_theme && rule.target != StyleTarget::Relationships) {
            report(Severity::Error, span(*key),
                "A theme colours what the document draws and cannot set a shape: give the kind its "
                "shape in "
                "`kind` or in the document's `style` block");
            continue;
        }
        if (k == "shape" && rule.target == StyleTarget::Relationships) {
            report(Severity::Warning, span(*key), "\"shape\" is ignored on relationships");
        } else if (k == "shape") {
            if (!number && is_qualified_name(value)) {
                check_shape(rule.kind.value_or(""), value, span(*decl->last_child()));
                // A block that names an element is checked against its kind once the model is read.
                if (rule.kind) {
                    rule_shapes_.push_back(
                        { model().styles.size(), value, span(*decl->last_child()) });
                }
            } else {
                report(Severity::Error, span(*decl->last_child()),
                    "A shape is a name, such as cylinder or alias:shape");
                continue;
            }
        } else {
            taken = check_block_entry(k, value, span(*key), *decl);
            // A side moves only a port: a block that names something else is checked once the model
            // is read.
            if (taken && k == "side" && rule.kind && !in_theme
                && rule.target != StyleTarget::Relationships) {
                rule_sides_.push_back({ model().styles.size(), value, span(*key) });
            }
        }
        if (word) {
            value = style_truth(std::move(value));
        }
        if (key_wins(said_keys, k, taken, *decl)) {
            rule.style.set(std::move(k), std::move(value));
        }
    }
    return rule;
}

} // namespace dd::dsl::lowering
