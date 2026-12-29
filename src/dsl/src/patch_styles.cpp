// The source patcher's plans for styles and themes: `style` blocks, theme definitions and the
// `theme` and `notation` declarations.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"

namespace dd::dsl::patching {

namespace {

    /// What a top-level statement is: `import`, `theme` (a theme statement), `themedef` (a
    /// declaration), `kind`, `style`, `model` or `view`.
    std::string_view statement_kind(std::string_view src, Span span)
    {
        auto text = src.substr(span.from, span.to - span.from);
        for (std::string_view kw : { "use", "import", "kind", "style", "model", "view" }) {
            if (text.substr(0, kw.size()) == kw) {
                return kw;
            }
        }
        if (text.substr(0, 5) == "theme") {
            return !text.empty() && text.back() == '}' ? "themedef" : "theme";
        }
        return "";
    }

    /// Inserts a top-level statement on its own, a blank line apart from its neighbours: after
    /// `after`'s line when given, else before the first statement of one of the `before` kinds (and
    /// the comment lines right above it), else at the end of the file.
    TextEdit insert_statement(std::string_view src, const SourceMap& map, const std::string& text,
        std::optional<Span> after, std::initializer_list<std::string_view> before)
    {
        if (after) {
            auto at = u32(line_end(src, after->to));
            return { at, at, "\n\n" + text };
        }
        for (const auto& statement : map.statements) {
            auto kind = statement_kind(src, statement);
            if (std::find(before.begin(), before.end(), kind) == before.end()) {
                continue;
            }
            std::size_t at = line_start(src, statement.from);
            if (!trim(src.substr(at, statement.from - at)).empty()) {
                break;
            }
            while (at > 0) {
                std::size_t prev = line_start(src, at - 1);
                auto line = trim(src.substr(prev, at - 1 - prev));
                if (line.substr(0, 2) != "//") {
                    break;
                }
                at = prev;
            }
            return { u32(at), u32(at), text + "\n\n" };
        }
        auto trimmed = trim_end(src);
        if (trimmed.empty()) {
            return { 0, u32(src.size()), text + "\n" };
        }
        return { u32(trimmed.size()), u32(src.size()), "\n\n" + text + "\n" };
    }

    /// Inserts a statement before the one at `next`, on its own line. `blank` separates them by an
    /// empty line.
    Plan insert_before(std::string_view src, Span next, const std::string& text, bool blank)
    {
        std::size_t ls = line_start(src, next.from);
        if (!trim(src.substr(ls, next.from - ls)).empty()) {
            return std::nullopt;
        }
        return std::vector<TextEdit> { { u32(ls), u32(ls), text + (blank ? "\n\n" : "\n") } };
    }

    /// Whether two statements are written with an empty line between them.
    bool blank_between(std::string_view src, Span a, Span b)
    {
        auto gap = src.substr(a.to, b.from > a.to ? b.from - a.to : 0);
        return gap.find("\n\n") != std::string_view::npos
            || gap.find("\n \n") != std::string_view::npos
            || std::count(gap.begin(), gap.end(), '\n') >= 2;
    }

    /// Where a new item of a run of top-level statements (style blocks, theme declarations) goes,
    /// at `index` among `existing`; nothing when the run is empty.
    std::optional<Plan> insert_in_run(std::string_view src, const std::vector<Span>& existing,
        std::size_t index, const std::string& text)
    {
        if (existing.empty()) {
            return std::nullopt;
        }
        std::size_t at = std::min(index, existing.size());
        bool blank = existing.size() < 2 || blank_between(src, existing[0], existing[1]);
        if (at < existing.size()) {
            return insert_before(src, existing[at], text, blank);
        }
        auto end = u32(line_end(src, existing.back().to));
        return Plan { std::vector<TextEdit> { { end, end, (blank ? "\n\n" : "\n") + text } } };
    }

    /// Appends `key value` entries (or `node` blocks) to a body: one per line in a multi-line body,
    /// side by side in a one-line one. An empty `{}` alone at the end of its line has no layout of
    /// its own to keep: its entries go one per line, as the printer writes a block.
    std::vector<TextEdit> append_entries(
        std::string_view src, Span body, const std::vector<std::string>& lines)
    {
        auto inside = src.substr(body.from, body.to - body.from);
        // Only a written `{…}` is a block whose layout can be kept or replaced.
        const bool closed = inside.size() >= 2 && inside.front() == '{' && inside.back() == '}';
        const bool empty = closed && inside.find('\n') == std::string_view::npos
            && trim(inside.substr(1, inside.size() - 2)).empty()
            && blank_or_comment(src.substr(body.to, line_end(src, body.to) - body.to));
        if (empty) {
            const std::string indent = indent_of(src, body.from) + std::string(kBodyIndent);
            std::string out = "{\n";
            for (const auto& entry : lines) {
                for (const auto& line : split_lines(entry)) {
                    out += (line.empty() ? "" : indent) + line + "\n";
                }
            }
            return { { body.from, body.to, out + indent_of(src, body.from) + "}" } };
        }
        // A body the parser recovered without its `}` has none to insert before: the entries go
        // after it.
        if (!closed) {
            return { { body.to, body.to, " " + join(lines, " ") } };
        }
        bool multi = inside.find('\n') != std::string_view::npos
            || std::any_of(lines.begin(), lines.end(),
                [](const auto& l) { return l.find('\n') != std::string::npos; });
        return insert_into_body(src, body, join(lines, multi ? "\n" : " "), Entries::SideBySide);
    }

    /// Edits that turn a body's `key value` entries from `before` into `after`: a changed value is
    /// rewritten where it is written (the last entry of a key, which wins), a dropped key's entries
    /// are deleted, and new keys are returned in `added` for the caller to append.
    void patch_entries(std::string_view src, const std::vector<EntrySource>& entries,
        const Style& before, const Style& after, std::vector<TextEdit>& edits,
        std::vector<std::string>& added)
    {
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto& entry = entries[i];
            const std::string* now = after.find(entry.key);
            if (!now) {
                edits.push_back(deletion(src, entry.span));
                continue;
            }
            bool last = std::none_of(entries.begin() + static_cast<std::ptrdiff_t>(i) + 1,
                entries.end(), [&](const EntrySource& e) { return e.key == entry.key; });
            const std::string* was = before.find(entry.key);
            if (last && (!was || *was != *now)) {
                edits.push_back(
                    { entry.span.from, entry.span.to, print_style_entry(entry.key, *now) });
            }
        }
        for (const auto& [k, v] : after) {
            if (std::none_of(entries.begin(), entries.end(),
                    [&](const EntrySource& e) { return e.key == k; })) {
                added.push_back(print_style_entry(k, v));
            }
        }
    }

    /// Whether a source map entry stands for something an import brought, written in another file.
    template <class Source> bool imported(const Source& source) { return source.decl == Span { }; }

    /// The declarations the text writes, without those of imports (which come first in the model).
    template <class Source> std::vector<Span> decls(const std::vector<Source>& sources)
    {
        std::vector<Span> out;
        for (const auto& s : sources) {
            if (!imported(s)) {
                out.push_back(s.decl);
            }
        }
        return out;
    }

    /// An index into a model list as an index into the text's own declarations: the imported ones
    /// come first.
    template <class Source>
    std::size_t own_index(const std::vector<Source>& sources, std::size_t index)
    {
        std::size_t skipped = 0;
        for (std::size_t i = 0; i < sources.size() && i < index; ++i) {
            skipped += imported(sources[i]) ? 1 : 0;
        }
        return index - skipped;
    }

    /// The last declaration the text writes itself, if any.
    template <class Source> std::optional<Span> last_own(const std::vector<Source>& sources)
    {
        for (auto it = sources.rbegin(); it != sources.rend(); ++it) {
            if (!imported(*it)) {
                return it->decl;
            }
        }
        return std::nullopt;
    }

    /// The last `use` or `import` line, which the printer writes first: a new statement goes
    /// after them.
    std::optional<Span> last_use(const SourceMap& map)
    {
        std::optional<Span> out;
        for (const auto& [_, s] : map.libraries) {
            if (!out || s.from > out->from) {
                out = s;
            }
        }
        for (const Span& s : map.imports) {
            if (!out || s.from > out->from) {
                out = s;
            }
        }
        return out;
    }

} // namespace

Plan plan_add_style(std::string_view src, const ParseResult& parsed, const StyleRule& rule,
    std::optional<std::size_t> index)
{
    const auto& map = parsed.source_map;
    if (map.styles.size() != parsed.model.styles.size()) {
        return std::nullopt;
    }
    std::string text = print_style_rule(rule);
    if (auto run = insert_in_run(src, decls(map.styles),
            own_index(map.styles, index.value_or(map.styles.size())), text)) {
        return *run;
    }
    // Styles come after the kinds they may name, as the printer writes them.
    std::optional<Span> after = last_own(map.kinds);
    if (!after) {
        after = map.theme;
    }
    if (!after) {
        after = last_own(map.themes);
    }
    if (!after) {
        after = last_use(map);
    }
    return std::vector<TextEdit> { insert_statement(src, map, text, after, { "model", "view" }) };
}

Plan plan_update_style(
    std::string_view src, const ParseResult& parsed, std::size_t index, const StyleRule& rule)
{
    const auto& map = parsed.source_map;
    if (map.styles.size() != parsed.model.styles.size() || index >= map.styles.size()) {
        return std::nullopt;
    }
    const StyleSource& ss = map.styles[index];
    const StyleRule& before = parsed.model.styles[index];
    std::vector<TextEdit> edits;
    if (before.target != rule.target || before.kind != rule.kind || before.tag != rule.tag) {
        edits.push_back({ ss.selector.from, ss.selector.to, print_style_selector(rule) });
    }
    std::vector<std::string> added;
    patch_entries(src, ss.entries, before.style, rule.style, edits, added);
    if (!added.empty()) {
        append(edits, append_entries(src, ss.body, added));
    }
    return merge_edits(std::move(edits));
}

Plan plan_set_theme(std::string_view src, const ParseResult& parsed, const op::SetTheme& o)
{
    const auto& map = parsed.source_map;
    std::optional<Span> written;
    if (o.view) {
        auto v = map.views.find(*o.view);
        if (v == map.views.end()) {
            return std::nullopt;
        }
        written = v->second.theme;
        if (!written) {
            if (!o.theme) {
                return std::vector<TextEdit> { };
            }
            return insert_into_body(src, v->second.body, "theme " + *o.theme);
        }
    } else {
        written = map.theme;
        if (!written) {
            if (!o.theme) {
                return std::vector<TextEdit> { };
            }
            std::optional<Span> after = last_own(map.themes);
            if (!after) {
                after = last_use(map);
            }
            return std::vector<TextEdit> { insert_statement(
                src, map, "theme " + *o.theme, after, { "kind", "style", "model", "view" }) };
        }
    }
    if (!o.theme) {
        return std::vector<TextEdit> { o.view ? deletion(src, *written)
                                              : statement_deletion(src, *written) };
    }
    return std::vector<TextEdit> { { written->from, written->to, "theme " + *o.theme } };
}

Plan plan_set_notation(std::string_view src, const ParseResult& parsed, const op::SetNotation& o)
{
    auto v = parsed.source_map.views.find(o.view);
    if (v == parsed.source_map.views.end()) {
        return std::nullopt;
    }
    const std::optional<Span>& written = v->second.notation;
    if (!written) {
        if (!o.notation) {
            return std::vector<TextEdit> { };
        }
        return insert_into_body(src, v->second.body, "notation " + *o.notation);
    }
    if (!o.notation) {
        return std::vector<TextEdit> { deletion(src, *written) };
    }
    return std::vector<TextEdit> { { written->from, written->to, "notation " + *o.notation } };
}

std::optional<std::size_t> theme_index(const ParseResult& parsed, std::string_view name)
{
    if (parsed.source_map.themes.size() != parsed.model.themes.size()) {
        return std::nullopt;
    }
    const auto& themes = parsed.model.themes;
    for (std::size_t i = 0; i < themes.size(); ++i) {
        if (themes[i].name == name) {
            return i;
        }
    }
    return std::nullopt;
}

Plan plan_add_theme(std::string_view src, const ParseResult& parsed, const ThemeDef& theme,
    std::optional<std::size_t> index)
{
    const auto& map = parsed.source_map;
    if (map.themes.size() != parsed.model.themes.size()) {
        return std::nullopt;
    }
    std::string text = print_theme_def(theme);
    if (auto run = insert_in_run(src, decls(map.themes),
            own_index(map.themes, index.value_or(map.themes.size())), text)) {
        return *run;
    }
    return std::vector<TextEdit> { insert_statement(
        src, map, text, last_use(map), { "theme", "kind", "style", "model", "view" }) };
}

Plan plan_update_theme(std::string_view src, const ParseResult& parsed, const ThemeDef& after)
{
    auto index = theme_index(parsed, after.name);
    if (!index) {
        return std::nullopt;
    }
    const ThemeSource& ts = parsed.source_map.themes[*index];
    const ThemeDef& before = parsed.model.themes[*index];
    std::vector<TextEdit> edits;
    if (before.base != after.base) {
        if (!after.base) {
            edits.push_back(clause_deletion(src, *ts.base));
        } else if (ts.base) {
            edits.push_back({ ts.base->from, ts.base->to, "extends " + *after.base });
        } else {
            edits.push_back({ ts.name.to, ts.name.to, " extends " + *after.base });
        }
    }
    std::vector<std::string> added;
    patch_entries(src, ts.entries, before.values, after.values, edits, added);

    // Its rules: a rule whose selector is in both lists, in the same order, stays where it is and
    // has its entries patched, so editing or removing one rule leaves the others as written.
    // Between two such rules, the old ones left over are rewritten in place (a changed selector) or
    // deleted, and new ones are written before the next rule that stays, or at the end.
    if (ts.rules.size() != before.rules.size()) {
        return std::nullopt;
    }
    auto same_selector = [](const StyleRule& a, const StyleRule& b) {
        return a.target == b.target && a.kind == b.kind && a.tag == b.tag;
    };
    auto patch_rule = [&](std::size_t i, const StyleRule& now) {
        const StyleRule& was = before.rules[i];
        const StyleSource& block = ts.rules[i];
        if (!same_selector(was, now)) {
            edits.push_back({ block.selector.from, block.selector.to, print_style_selector(now) });
        }
        std::vector<std::string> rule_added;
        patch_entries(src, block.entries, was.style, now.style, edits, rule_added);
        if (!rule_added.empty()) {
            append(edits, append_entries(src, block.body, rule_added));
        }
    };
    std::size_t next_before = 0; // the first old rule not yet kept, rewritten or deleted
    std::vector<const StyleRule*> pending; // new rules since the last kept one
    // Settles the old rules before `stop` and the new ones pending: pairs rewritten in place, the
    // rest deleted or inserted before the rule at `stop` (appended when it is the end).
    auto settle = [&](std::size_t stop) -> bool {
        std::size_t k = 0;
        for (; next_before < stop && k < pending.size(); ++next_before, ++k) {
            patch_rule(next_before, *pending[k]);
        }
        for (; next_before < stop; ++next_before) {
            edits.push_back(deletion(src, ts.rules[next_before].decl));
        }
        if (k == pending.size()) {
            pending.clear();
            return true;
        }
        std::vector<std::string> rest;
        for (; k < pending.size(); ++k) {
            rest.push_back(print_style_rule(*pending[k]));
        }
        pending.clear();
        if (stop == before.rules.size()) {
            added.insert(added.end(), rest.begin(), rest.end());
            return true;
        }
        const Span& next = ts.rules[stop].decl;
        std::size_t ls = line_start(src, next.from);
        if (!trim(src.substr(ls, next.from - ls)).empty()) {
            return false; // a one-line body
        }
        std::string indent = indent_of(src, next.from);
        std::string text;
        for (const auto& rule : rest) {
            for (const auto& line : split_lines(rule)) {
                text += (line.empty() ? "" : indent) + line + "\n";
            }
        }
        edits.push_back({ u32(ls), u32(ls), std::move(text) });
        return true;
    };
    for (const StyleRule& now : after.rules) {
        std::size_t i = next_before;
        while (i < before.rules.size() && !same_selector(before.rules[i], now)) {
            ++i;
        }
        if (i == before.rules.size()) {
            pending.push_back(&now);
            continue;
        }
        if (!settle(i)) {
            return std::nullopt;
        }
        patch_rule(i, now);
        next_before = i + 1;
    }
    if (!settle(before.rules.size())) {
        return std::nullopt;
    }
    if (!added.empty()) {
        append(edits, append_entries(src, ts.body, added));
    }
    return merge_edits(std::move(edits));
}

} // namespace dd::dsl::patching
