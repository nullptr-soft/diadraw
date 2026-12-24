#include "host/styles.hpp"

#include <algorithm>
#include <numeric>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/render/svg.hpp"

#include "ascii.hpp"

namespace dd::host {

namespace {

    using detail::trim_ascii;

    std::vector<std::string_view> lines_of(std::string_view text)
    {
        std::vector<std::string_view> out;
        std::size_t start = 0;
        while (start <= text.size()) {
            auto end = text.find('\n', start);
            if (end == std::string_view::npos) {
                end = text.size();
            }
            out.push_back(text.substr(start, end - start));
            start = end + 1;
        }
        return out;
    }

    /// The `:` that ends a line's selector, or npos: the last one outside double quotes before the
    /// first `=` outside them (a selector may hold a library's colon, `uml:inherits`, and keys
    /// never do), else the last one outside quotes that is not between two words.
    std::size_t colon_of(std::string_view line)
    {
        bool quoted = false;
        std::size_t colon = std::string_view::npos;
        for (std::size_t i = 0; i < line.size(); ++i) {
            if (line[i] == '\\' && quoted) {
                ++i;
            } else if (line[i] == '"') {
                quoted = !quoted;
            } else if (!quoted && line[i] == '=') {
                return colon;
            } else if (!quoted && line[i] == ':') {
                colon = i;
            }
        }
        // No keys: a colon between two words is a library's (`uml:class`), not the selector's end.
        auto word = [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
        };
        if (colon != std::string_view::npos && colon > 0 && colon + 1 < line.size()
            && word(line[colon - 1]) && word(line[colon + 1])) {
            return std::string_view::npos;
        }
        return colon;
    }

    bool starts_word(std::string_view s, std::string_view word)
    {
        if (s.substr(0, word.size()) != word) {
            return false;
        }
        return s.size() == word.size() || s[word.size()] == ' ' || s[word.size()] == '\t';
    }

    /// `*`, `kind`, `tag "x"`, `kind tag "x"`, `relationship`, `relationship kind`, each
    /// relationship form with an optional `tag "x"`.
    Result<StyleRule> parse_selector(std::string_view text)
    {
        StyleRule rule;
        std::string_view rest = trim_ascii(text);
        auto bad = [&] {
            return Error { "\"" + std::string(trim_ascii(text))
                + "\" is not a selector: write *, a kind or an element, tag \"…\", one of those "
                  "and a tag, or relationship and "
                  "an optional relationship kind" };
        };
        // The word up to a blank, as the rule's kind; what follows it is left in `rest`.
        auto take_kind = [&] {
            std::size_t end = 0;
            while (end < rest.size() && rest[end] != ' ' && rest[end] != '\t') {
                ++end;
            }
            rule.kind = std::string(rest.substr(0, end));
            rest = trim_ascii(rest.substr(end));
        };
        if (starts_word(rest, "relationship")) {
            rule.target = StyleTarget::Relationships;
            rest = trim_ascii(rest.substr(12));
            if (!rest.empty() && !starts_word(rest, "tag")) {
                take_kind();
            }
        } else if (!rest.empty() && rest.front() == '*') {
            rest = trim_ascii(rest.substr(1));
        } else if (!starts_word(rest, "tag")) {
            if (rest.empty()) {
                return bad();
            }
            take_kind();
        }
        if (!rest.empty()) {
            if (!starts_word(rest, "tag")) {
                return bad();
            }
            rest = trim_ascii(rest.substr(3));
            if (rest.size() >= 2 && rest.front() == '"' && rest.back() == '"') {
                rule.tag = dsl::unquote(rest);
            } else {
                rule.tag = std::string(rest);
            }
            if (rule.tag->empty()) {
                return bad();
            }
        }
        return rule;
    }

    /// `after` with the keys `before` has first, in `before`'s order, so a patched block parses
    /// back to the same order.
    Style ordered(const Style& before, const Style& after)
    {
        Style out;
        for (const auto& [k, _] : before) {
            if (const std::string* v = after.find(k)) {
                out.set(k, *v);
            }
        }
        for (const auto& [k, v] : after) {
            if (!before.find(k)) {
                out.set(k, v);
            }
        }
        return out;
    }

    std::string selector_of(const StyleRule& rule) { return dsl::print_style_selector(rule); }

    Operation one(std::vector<Operation> ops)
    {
        if (ops.size() == 1) {
            return std::move(ops.front());
        }
        return op::Batch { std::move(ops) };
    }

    /// `key=value` per line (values may hold `;`).
    Style parse_key_lines(std::string_view text)
    {
        Style out;
        for (auto line : lines_of(text)) {
            line = trim_ascii(line);
            if (line.empty()) {
                continue;
            }
            auto eq = line.find('=');
            auto key = trim_ascii(line.substr(0, eq));
            if (key.empty()) {
                continue;
            }
            out.set(std::string(key),
                eq == std::string_view::npos ? "" : std::string(trim_ascii(line.substr(eq + 1))));
        }
        return out;
    }

    std::string print_key_lines(const Style& style)
    {
        std::string out;
        for (const auto& [k, v] : style) {
            out += (out.empty() ? "" : "\n") + k + "=" + v;
        }
        return out;
    }

    /// Theme names the renderer can draw: built in, declared, or `alias:name` of a used library.
    bool known_theme(const Model& model, const std::string& name)
    {
        if (find_theme(name)) {
            return true;
        }
        if (std::any_of(model.themes.begin(), model.themes.end(),
                [&](const ThemeDef& t) { return t.name == name; })) {
            return true;
        }
        auto dot = name.find(':');
        if (dot == std::string::npos || !model.libraries) {
            return false;
        }
        return std::any_of(model.libraries->begin(), model.libraries->end(),
            [&](const LibraryUse& u) { return u.alias == name.substr(0, dot); });
    }

    const ThemeDef* declared_theme(const Model& model, std::string_view name)
    {
        for (const auto& t : model.themes) {
            if (t.name == name) {
                return &t;
            }
        }
        return nullptr;
    }

} // namespace

std::string style_lines(const std::vector<StyleRule>& rules, const std::vector<std::size_t>& shown)
{
    std::string out;
    for (std::size_t i : shown) {
        if (i >= rules.size()) {
            continue;
        }
        out += (out.empty() ? "" : "\n") + selector_of(rules[i]) + ": "
            + dsl::print_style_text(rules[i].style);
    }
    return out;
}

Result<std::vector<StyleRule>> parse_style_lines(std::string_view text)
{
    std::vector<StyleRule> out;
    int number = 0;
    for (auto line : lines_of(text)) {
        ++number;
        line = trim_ascii(line);
        if (line.empty()) {
            continue;
        }
        auto colon = colon_of(line);
        if (colon == std::string_view::npos) {
            return Error { "Line " + std::to_string(number)
                + ": write a selector, a colon and the keys: container: fill=#438dd5" };
        }
        auto rule = parse_selector(line.substr(0, colon));
        if (!rule) {
            return Error { "Line " + std::to_string(number) + ": " + rule.error().message };
        }
        rule->style = dsl::parse_style_text(trim_ascii(line.substr(colon + 1)));
        // As adding the block would refuse it, so an inspector can say which line.
        if (auto problem = rule->problem()) {
            return Error { "Line " + std::to_string(number) + ": " + problem->message };
        }
        out.push_back(std::move(*rule));
    }
    return out;
}

std::optional<Operation> style_operation(const std::vector<StyleRule>& rules,
    const std::vector<std::size_t>& shown, std::vector<StyleRule> wanted)
{
    // Match shown blocks to wanted lines by selector (longest common subsequence), then pair what
    // is left between two matches in order: those are blocks whose selector changed.
    const std::size_t n = shown.size(), m = wanted.size();
    std::vector<std::vector<std::size_t>> lcs(n + 1, std::vector<std::size_t>(m + 1, 0));
    for (std::size_t a = n; a-- > 0;) {
        for (std::size_t b = m; b-- > 0;) {
            lcs[a][b] = selector_of(rules[shown[a]]) == selector_of(wanted[b])
                ? lcs[a + 1][b + 1] + 1
                : std::max(lcs[a + 1][b], lcs[a][b + 1]);
        }
    }
    std::vector<std::optional<std::size_t>> match(n); // shown position → wanted line
    {
        std::size_t a = 0, b = 0, gap_a = 0, gap_b = 0;
        auto pair_gap = [&](std::size_t to_a, std::size_t to_b) {
            for (; gap_a < to_a && gap_b < to_b; ++gap_a, ++gap_b) {
                match[gap_a] = gap_b;
            }
        };
        while (a < n && b < m) {
            if (selector_of(rules[shown[a]]) == selector_of(wanted[b])) {
                pair_gap(a, b);
                match[a] = b;
                gap_a = ++a;
                gap_b = ++b;
            } else if (lcs[a + 1][b] >= lcs[a][b + 1]) {
                ++a;
            } else {
                ++b;
            }
        }
        pair_gap(n, m);
    }
    std::vector<bool> placed(m, false);
    for (const auto& w : match) {
        if (w) {
            placed[*w] = true;
        }
    }
    for (std::size_t a = 0; a < n; ++a) {
        if (match[a]) {
            wanted[*match[a]].style = ordered(rules[shown[a]].style, wanted[*match[a]].style);
        }
    }

    // The blocks after the edit: unshown ones stay, shown ones become their lines, and new lines go
    // before the next matched one (or after the last shown block).
    struct Slot {
        std::optional<std::size_t> old;
        StyleRule rule;
    };
    std::vector<Slot> slots;
    std::size_t next = 0; // next wanted line to place
    auto flush = [&](std::size_t upto) {
        for (; next < upto; ++next) {
            if (!placed[next]) {
                slots.push_back({ std::nullopt, wanted[next] });
            }
        }
    };
    std::size_t at = 0; // position in `shown`
    for (std::size_t i = 0; i < rules.size(); ++i) {
        if (at < n && shown[at] == i) {
            if (match[at]) {
                flush(*match[at]);
                slots.push_back({ i, wanted[*match[at]] });
                next = std::max(next, *match[at] + 1);
            }
            if (++at == n) {
                flush(m);
            }
        } else {
            slots.push_back({ i, rules[i] });
        }
    }
    flush(m);

    std::vector<Operation> ops;
    for (std::size_t a = n; a-- > 0;) {
        if (!match[a]) {
            ops.push_back(op::RemoveStyleRule { shown[a] });
        }
    }
    for (std::size_t p = 0; p < slots.size(); ++p) {
        const Slot& s = slots[p];
        if (!s.old) {
            ops.push_back(op::AddStyleRule { s.rule, p });
        } else {
            const StyleRule& was = rules[*s.old];
            bool same = was.target == s.rule.target && was.kind == s.rule.kind
                && was.tag == s.rule.tag
                && dsl::print_style_text(was.style) == dsl::print_style_text(s.rule.style);
            if (!same) {
                ops.push_back(op::UpdateStyleRule { p, s.rule });
            }
        }
    }
    if (ops.empty()) {
        return std::nullopt;
    }
    return one(std::move(ops));
}

std::optional<std::size_t> own_style(const Model& model, std::string_view id)
{
    if (model.kind_in_use(id)) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < model.styles.size(); ++i) {
        const StyleRule& rule = model.styles[i];
        if (rule.kind && *rule.kind == id && !rule.tag && rule.target == StyleTarget::Elements) {
            return i;
        }
    }
    return std::nullopt;
}

Result<std::optional<Operation>> own_style_operation(
    const Model& model, std::string_view id, const Style& wanted)
{
    using Out = std::optional<Operation>;
    auto own = own_style(model, id);
    if (wanted.empty()) {
        if (!own) {
            return Out { };
        }
        return Out { op::RemoveStyleRule { *own } };
    }
    if (model.kind_in_use(id)) {
        return Error { "\"" + std::string(id)
            + "\" is also a kind: a style block of that name styles every " + std::string(id)
            + ", so it cannot have a look of its own" };
    }
    StyleRule rule { StyleTarget::Elements, std::string(id), std::nullopt, wanted };
    if (!own) {
        return Out { op::AddStyleRule { std::move(rule), std::nullopt } };
    }
    rule.style = ordered(model.styles[*own].style, wanted);
    if (dsl::print_style_text(rule.style) == dsl::print_style_text(model.styles[*own].style)) {
        return Out { };
    }
    return Out { op::UpdateStyleRule { *own, std::move(rule) } };
}

namespace {

    /// The kinds a style block for `element` may name: its own and those it is built on.
    std::vector<std::string> lineage_of(
        const Model& model, const Element& element, const KindBaseResolver& library)
    {
        return kind_lineage(model.kinds, element.written_kind(),
            library ? library : library::builtin_kind_bases(model.libraries));
    }

} // namespace

std::vector<std::size_t> styles_for(
    const Model& model, const Element& element, const KindBaseResolver& library)
{
    std::vector<std::size_t> out;
    auto own = own_style(model, element.id);
    const auto lineage = lineage_of(model, element, library);
    for (std::size_t i = 0; i < model.styles.size(); ++i) {
        if (i != own && model.styles[i].applies_to(element, lineage)) {
            out.push_back(i);
        }
    }
    return out;
}

std::string shared_styles(
    const Model& model, const Element& element, const KindBaseResolver& library)
{
    return style_lines(model.styles, styles_for(model, element, library));
}

Result<std::optional<Operation>> shared_styles_operation(const Model& model, const Element& element,
    std::string_view typed, const KindBaseResolver& library)
{
    auto wanted = parse_style_lines(typed);
    if (!wanted) {
        return wanted.error();
    }
    const auto lineage = lineage_of(model, element, library);
    for (const auto& rule : *wanted) {
        if (!rule.applies_to(element, lineage)) {
            return Error { "style " + selector_of(rule) + " does not apply to " + element.id
                + "; edit it with nothing selected" };
        }
    }
    return style_operation(model.styles, styles_for(model, element, library), std::move(*wanted));
}

std::optional<std::string> view_theme(const Model& model, const std::string& view)
{
    if (const View* v = model.views.find(view); v && v->theme) {
        return v->theme;
    }
    return model.theme;
}

DocumentFields document_fields(const Model& model, const std::string& view)
{
    DocumentFields f;
    f.title = model.title.value_or("");
    f.description = model.description.value_or("");
    f.theme = model.theme.value_or("");
    if (const View* v = model.views.find(view)) {
        f.view_theme = v->theme.value_or("");
        f.view_notation = v->notation.value_or("");
    }
    std::vector<std::size_t> all(model.styles.size());
    std::iota(all.begin(), all.end(), std::size_t { 0 });
    f.styles = style_lines(model.styles, all);
    if (auto name = view_theme(model, view)) {
        if (const ThemeDef* t = declared_theme(model, *name)) {
            f.declared = t->name;
            f.extends = t->base.value_or("");
            f.theme_keys = print_key_lines(t->values);
            std::vector<std::size_t> rules(t->rules.size());
            std::iota(rules.begin(), rules.end(), std::size_t { 0 });
            f.theme_rules = style_lines(t->rules, rules);
        }
    }
    return f;
}

Result<std::optional<Operation>> document_operation(
    const Model& model, const std::string& view, const DocumentFields& typed)
{
    DocumentFields now = document_fields(model, view);
    std::vector<Operation> ops;
    std::vector<std::string> declaring;

    // The title and the description, trimmed: a blank field clears its part.
    auto said = [](std::string_view text) {
        std::string_view t = trim_ascii(text);
        return t.empty() ? std::nullopt : std::optional<std::string>(t);
    };
    if (typed.title != now.title || typed.description != now.description) {
        // A field not typed in keeps the model's own value, blanks and all.
        op::DescribeModel describe {
            typed.title == now.title ? model.title : said(typed.title),
            typed.description == now.description ? model.description : said(typed.description),
        };
        if (describe.title != model.title || describe.description != model.description) {
            ops.push_back(std::move(describe));
        }
    }

    // A theme name nobody knows starts a new theme from the one it replaces.
    auto pick = [&](std::optional<ViewId> target, std::string_view typed_name,
                    const std::string& was) {
        std::string name(trim_ascii(typed_name));
        if (name == was) {
            return;
        }
        if (!name.empty() && !known_theme(model, name)
            && std::find(declaring.begin(), declaring.end(), name) == declaring.end()) {
            ThemeDef def;
            def.name = name;
            auto base = target ? view_theme(model, *target) : model.theme;
            if (base && *base != name && *base != "default") {
                def.base = *base;
            }
            ops.push_back(op::AddTheme { std::move(def), std::nullopt });
            declaring.push_back(name);
        }
        ops.push_back(
            op::SetTheme { std::move(target), name.empty() ? std::nullopt : std::optional(name) });
    };
    // A theme is named by a word, or a library's by alias:name; `acme.corporate` is neither.
    for (const auto& [typed_name, was] :
        { std::pair<std::string_view, std::string_view> { typed.theme, now.theme },
            std::pair<std::string_view, std::string_view> { typed.view_theme, now.view_theme } }) {
        if (auto name = trim_ascii(typed_name);
            name != was && !name.empty() && !is_qualified_name(name)) {
            return Error { "A theme is a word, or a library's alias:name, such as acme:corporate" };
        }
    }
    pick(std::nullopt, typed.theme, now.theme);
    if (model.views.find(view)) {
        pick(view, typed.view_theme, now.view_theme);
    }
    if (std::string notation(trim_ascii(typed.view_notation));
        model.views.find(view) && notation != now.view_notation) {
        if (!notation.empty() && !is_library_ref(notation)) {
            return Error { "A notation is a library's: write alias:name, such as er:chen" };
        }
        ops.push_back(op::SetNotation {
            view, notation.empty() ? std::nullopt : std::optional(std::move(notation)) });
    }

    if (typed.styles != now.styles) {
        auto wanted = parse_style_lines(typed.styles);
        if (!wanted) {
            return wanted.error();
        }
        std::vector<std::size_t> all(model.styles.size());
        for (std::size_t i = 0; i < all.size(); ++i) {
            all[i] = i;
        }
        if (auto op = style_operation(model.styles, all, std::move(*wanted))) {
            ops.push_back(std::move(*op));
        }
    }

    const ThemeDef* declared
        = typed.declared.empty() ? nullptr : declared_theme(model, typed.declared);
    if (declared
        && (typed.extends != now.extends || typed.theme_keys != now.theme_keys
            || typed.theme_rules != now.theme_rules)) {
        ThemeDef def = *declared;
        std::string base(trim_ascii(typed.extends));
        def.base = base.empty() ? std::nullopt : std::optional(base);
        def.values = ordered(declared->values, parse_key_lines(typed.theme_keys));
        if (typed.theme_rules != now.theme_rules) {
            auto wanted = parse_style_lines(typed.theme_rules);
            if (!wanted) {
                return Error { "Rules, "
                    + detail::lower_first(wanted.error().message) }; // "Line 2: …"
            }
            // A rule that keeps its selector keeps its key order.
            std::vector<bool> used(declared->rules.size(), false);
            for (auto& rule : *wanted) {
                for (std::size_t i = 0; i < declared->rules.size(); ++i) {
                    if (!used[i] && selector_of(declared->rules[i]) == selector_of(rule)) {
                        used[i] = true;
                        rule.style = ordered(declared->rules[i].style, rule.style);
                        break;
                    }
                }
            }
            def.rules = std::move(*wanted);
        }
        if (!(def == *declared)) {
            ops.push_back(op::UpdateTheme { std::move(def) });
        }
    }
    if (ops.empty()) {
        return std::optional<Operation> { };
    }
    return std::optional(one(std::move(ops)));
}

} // namespace dd::host
