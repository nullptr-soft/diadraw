// The source patcher's plans for looks: `style` blocks, theme and kind definitions, and the `theme`
// and `notation` declarations.

#include "patching.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/render/svg.hpp"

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

    /// The statement a first kind or style block goes after: the document's theme, else its last
    /// theme declaration, else the last import.
    std::optional<Span> last_above_kinds(const SourceMap& map)
    {
        if (map.theme) {
            return map.theme;
        }
        const auto theme = last_own(map.themes);
        return theme ? theme : last_use(map);
    }

} // namespace

/// Puts a new `style` block among the others, or after the kinds when there is none.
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
        after = last_above_kinds(map);
    }
    return std::vector<TextEdit> { insert_statement(src, map, text, after, { "model", "view" }) };
}

/// Rewrites a block's selector if it changed, and only the entries that did.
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

std::vector<TextEdit> look_edits(std::string_view src, const LookSource& look, const Style& before,
    const Style& after, std::string_view indent)
{
    const std::string_view body = src.substr(look.body.from, look.body.to - look.body.from);
    const std::size_t column = look.body.from - line_start(src, look.body.from);
    const auto whole = [&] {
        return std::vector<TextEdit> { { look.body.from, look.body.to,
            print_decoration_look(after, column, indent) } };
    };
    // What the body holds once `edits` are made: nothing but its braces and blanks.
    const auto emptied = [](std::string_view text) {
        return trim(text).find_first_not_of("{} \t\r\n") == std::string_view::npos;
    };
    if (emptied(body)) {
        return after.empty() ? std::vector<TextEdit> { } : whole();
    }

    // A fontStyle says bold and italic too, so where one is written the three change together.
    static constexpr std::array<std::string_view, 3> kFont = { "fontStyle", "bold", "italic" };
    const bool font_style = std::ranges::any_of(
        look.entries, [&](const EntrySource& e) { return e.key == kFont.front(); });
    const auto of_font = [&](std::string_view key) {
        return font_style && std::ranges::find(kFont, key) != kFont.end();
    };
    std::vector<EntrySource> own;
    std::vector<Span> font;
    for (const EntrySource& entry : look.entries) {
        if (of_font(entry.key)) {
            font.push_back(entry.span);
        } else if (before.find(entry.key) || after.find(entry.key)) {
            own.push_back(entry); // the others say nothing the decoration takes
        }
    }
    const auto without_font = [&](const Style& style) {
        Style out;
        for (const auto& [key, value] : style) {
            if (!of_font(key)) {
                out.set(key, value);
            }
        }
        return out;
    };
    std::vector<TextEdit> edits;
    std::vector<std::string> added;
    patch_entries(src, own, without_font(before), without_font(after), edits, added);
    const auto says = [](const Style& style, std::string_view key) {
        const std::string* value = style.find(key);
        return value ? std::optional<std::string_view>(*value) : std::nullopt;
    };
    if (!font.empty() && std::ranges::any_of(kFont, [&](std::string_view key) {
            return says(before, key) != says(after, key);
        })) {
        std::vector<std::string> now;
        for (std::string_view key : kFont) {
            if (const auto value = says(after, key)) {
                now.push_back(print_style_entry(key, *value));
            }
        }
        const std::string between
            = after_on_its_line(src, font.front()) ? "\n" + indent_of(src, font.front().from) : " ";
        for (const Span& entry : font) {
            if (&entry == &font.front() && !now.empty()) {
                edits.push_back({ entry.from, entry.to, join(now, between) });
            } else {
                edits.push_back(deletion(src, entry));
            }
        }
    }
    if (!added.empty()) {
        append(edits, append_entries(src, look.body, added));
    }
    edits = merge_edits(std::move(edits));

    std::vector<TextEdit> inside = edits;
    for (TextEdit& e : inside) {
        e.from -= look.body.from;
        e.to -= look.body.from;
    }
    const std::string now = apply_edits(body, inside);
    if (after.empty() && emptied(now)) {
        return { clause_deletion(src, look.body) };
    }
    // One that gets too long for its line, or longer there by a key, is written as the printer
    // writes such a look, one key to a line, unless it holds something the printer leaves out.
    if (now.find('\n') == std::string::npos
        && (!added.empty() || column + body.size() <= kLookLineWidth)
        && column + now.size() > kLookLineWidth && own.size() + font.size() == look.entries.size()
        && body.find("/*") == std::string_view::npos) {
        return whole();
    }
    return edits;
}

/// Rewrites, adds or removes a `theme` statement, of the document or of one view.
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
        return o.view ? std::vector<TextEdit> { deletion(src, *written) }
                      : cut_statements(src, { *written });
    }
    return std::vector<TextEdit> { { written->from, written->to, "theme " + *o.theme } };
}

/// Rewrites, adds or removes a view's `notation`.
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

/// Where the theme of that name is among the document's, or nothing.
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

/// Puts a new theme among the others, or after the imports when there is none.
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

namespace {

    /// A `theme brand` or an `extends brand`, and the name in it.
    struct ThemeUse {
        const Node* clause;
        const Node* name;
    };

    /// Where the text names themes.
    struct ThemeUses {
        /// The `theme` statements of one place, the document or a view, in the order of the text.
        struct Place {
            bool in_view = false;
            std::vector<ThemeUse> statements;
        };
        std::vector<Place> places;
        std::vector<ThemeUse> bases; ///< what the themes that the text declares extend
    };

    ThemeUses theme_uses(const ParseResult& parsed)
    {
        ThemeUses out;
        const auto add = [](std::vector<ThemeUse>& to, const Node* clause) {
            if (const Node* name = clause ? clause->child(NodeType::QualifiedName) : nullptr) {
                to.push_back({ clause, name });
            }
        };
        ThemeUses::Place document;
        for (const Node& child : parsed.tree.root.children) {
            if (child.type == NodeType::ThemeDecl) {
                add(document.statements, &child);
            } else if (child.type == NodeType::ThemeDef) {
                add(out.bases, child.child(NodeType::ThemeBase));
            } else if (child.type == NodeType::ViewBlock) {
                ThemeUses::Place view { true, { } };
                if (const Node* body = child.child(NodeType::ViewBody)) {
                    for (const Node& item : body->children) {
                        if (item.type == NodeType::ThemeDecl) {
                            add(view.statements, &item);
                        }
                    }
                }
                out.places.push_back(std::move(view));
            }
        }
        out.places.push_back(std::move(document));
        return out;
    }

    /// The name that `use` has in the text.
    std::string_view named(std::string_view src, const ThemeUse& use)
    {
        return src.substr(use.name->from, use.name->to - use.name->from);
    }

    /// The edit that writes `name` where `use` has its own.
    TextEdit renamed(const ThemeUse& use, const std::string& name)
    {
        return { use.name->from, use.name->to, name };
    }

    /// Where the `theme` statements that count start: of several in one place, one does.
    std::set<std::uint32_t> counting_themes(const SourceMap& map)
    {
        std::set<std::uint32_t> out;
        if (map.theme) {
            out.insert(map.theme->from);
        }
        for (const auto& [id, view] : map.views) {
            if (view.theme) {
                out.insert(view.theme->from);
            }
        }
        return out;
    }

} // namespace

std::optional<std::size_t> theme_named_at(
    std::string_view src, const ParseResult& parsed, std::string_view name)
{
    std::optional<std::size_t> first;
    const auto look = [&](const std::vector<ThemeUse>& uses) {
        for (const ThemeUse& use : uses) {
            if (named(src, use) == name) {
                first = std::min<std::size_t>(first.value_or(src.size()), use.name->from);
            }
        }
    };
    const ThemeUses uses = theme_uses(parsed);
    look(uses.bases);
    for (const auto& place : uses.places) {
        look(place.statements);
    }
    return first;
}

Plan plan_remove_theme(std::string_view src, const ParseResult& parsed, const std::string& name)
{
    const auto index = theme_index(parsed, name);
    if (!index) {
        return std::nullopt;
    }
    const Span& decl = parsed.source_map.themes[*index].decl;
    const auto& blocks = parsed.tree.root.children;
    const auto block = std::ranges::lower_bound(blocks, decl.from, { }, &Node::from);
    if (block == blocks.end() || block->from != decl.from || is_left_open(*block)) {
        return std::nullopt; // it holds the statements after it, which the model does not
    }
    std::optional<std::string> base = parsed.model.themes[*index].base;
    if (base == name || base == "default") {
        base.reset();
    }
    // Without a theme, a view takes the document's.
    const std::optional<std::string> documents
        = parsed.model.theme == name ? base : parsed.model.theme;
    std::optional<std::string> in_view = base;
    if (!in_view && documents.value_or("default") != "default") {
        in_view = "default";
    }

    const ThemeUses uses = theme_uses(parsed);
    const std::set<std::uint32_t> counting = counting_themes(parsed.source_map);
    std::vector<Span> statements { decl };
    std::vector<TextEdit> edits;
    for (const auto& place : uses.places) {
        const std::optional<std::string>& instead = place.in_view ? in_view : base;
        // Another statement of the place would count when the one that does goes, or names a theme
        // that there is none of then. Whether a library has its theme is not known here.
        const bool known = instead && (find_theme(*instead) || theme_index(parsed, *instead));
        const bool alone = !known && std::ranges::any_of(place.statements, [&](const ThemeUse& u) {
            return named(src, u) == name && counting.contains(u.clause->from);
        });
        for (const ThemeUse& use : place.statements) {
            const bool names_it = named(src, use) == name;
            const bool counts = counting.contains(use.clause->from);
            if (names_it && instead && (counts || !alone)) {
                edits.push_back(renamed(use, *instead));
            } else if (names_it || alone) {
                const Span clause { use.clause->from, use.clause->to };
                if (place.in_view) {
                    edits.push_back(deletion(src, clause));
                } else {
                    statements.push_back(clause);
                }
            }
        }
    }
    for (const ThemeUse& use : uses.bases) {
        const Span clause { use.clause->from, use.clause->to };
        // What the theme itself extends goes with it.
        if (named(src, use) == name && (clause.from < decl.from || clause.from >= decl.to)) {
            edits.push_back(base ? renamed(use, *base) : clause_deletion(src, clause));
        }
    }
    append(edits, cut_statements(src, statements));
    return merge_edits(std::move(edits));
}

Plan plan_rename_theme(std::string_view src, const ParseResult& parsed, const op::RenameTheme& o)
{
    const auto index = theme_index(parsed, o.name);
    if (!index) {
        return std::nullopt;
    }
    const Span& name = parsed.source_map.themes[*index].name;
    std::vector<TextEdit> edits { { name.from, name.to, o.to } };
    const auto follow = [&](const std::vector<ThemeUse>& uses) {
        for (const ThemeUse& use : uses) {
            if (named(src, use) == o.name) {
                edits.push_back(renamed(use, o.to));
            }
        }
    };
    const ThemeUses uses = theme_uses(parsed);
    follow(uses.bases);
    for (const auto& place : uses.places) {
        follow(place.statements);
    }
    return edits;
}

/// Rewrites what a theme extends and those of its entries and rules that changed.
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

std::optional<std::size_t> kind_index(const ParseResult& parsed, std::string_view name)
{
    if (parsed.source_map.kinds.size() != parsed.model.kinds.size()) {
        return std::nullopt;
    }
    const auto& kinds = parsed.model.kinds;
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        if (kinds[i].name == name) {
            return i;
        }
    }
    return std::nullopt;
}

Plan plan_add_kind(std::string_view src, const ParseResult& parsed, const KindDef& kind,
    std::optional<std::size_t> index)
{
    const auto& map = parsed.source_map;
    if (map.kinds.size() != parsed.model.kinds.size()) {
        return std::nullopt;
    }
    const std::string text = print_kind_def(kind);
    if (auto run = insert_in_run(
            src, decls(map.kinds), own_index(map.kinds, index.value_or(map.kinds.size())), text)) {
        return *run;
    }
    return std::vector<TextEdit> { insert_statement(
        src, map, text, last_above_kinds(map), { "style", "model", "view" }) };
}

namespace {

    /// Calls `f` with each name in the tree that stands for a kind, and with the node it is in: an
    /// element's kind, a line's, what a kind is built on, and what a style block or a view's
    /// selector picks by. A name in a view's list can be an element's too: no kind has its name.
    template <class F> void each_kind_name(const Node& node, const F& f)
    {
        const bool lists = node.type == NodeType::Include || node.type == NodeType::Exclude
            || node.type == NodeType::ViewSelector || node.type == NodeType::Arrow;
        for (const Node& child : node.children) {
            if (child.type == NodeType::ElementKind
                || (lists && child.type == NodeType::QualifiedName)) {
                f(child, node);
            } else {
                each_kind_name(child, f);
            }
        }
    }

    /// The declaration of the document's kind at `index`; null for one an import brought.
    const Node* kind_node(const ParseResult& parsed, std::size_t index)
    {
        const Span& decl = parsed.source_map.kinds[index].decl;
        const auto& blocks = parsed.tree.root.children;
        const auto block = std::ranges::lower_bound(blocks, decl.from, { }, &Node::from);
        return block == blocks.end() || block->from != decl.from || block->type != NodeType::KindDef
            ? nullptr
            : &*block;
    }

} // namespace

std::optional<std::size_t> kind_named_at(
    std::string_view src, const ParseResult& parsed, std::string_view name)
{
    std::optional<std::size_t> first;
    each_kind_name(parsed.tree.root, [&](const Node& kind, const Node&) {
        if (src.substr(kind.from, kind.to - kind.from) == name) {
            first = std::min<std::size_t>(first.value_or(src.size()), kind.from);
        }
    });
    return first;
}

Plan plan_remove_kind(std::string_view src, const ParseResult& parsed, const std::string& name)
{
    const auto index = kind_index(parsed, name);
    const Node* decl = index ? kind_node(parsed, *index) : nullptr;
    if (!decl || is_left_open(*decl)) {
        return std::nullopt; // it holds the statements after it, which the model does not
    }
    std::optional<std::string> base = parsed.model.kinds[*index].base;
    if (base == name) {
        base.reset();
    }
    const auto span_of = [](const Node& node) { return Span { node.from, node.to }; };
    std::vector<Span> statements { span_of(*decl) };
    std::vector<TextEdit> edits;
    const auto drop_blocks = [&](const Node& parent, const auto& drop) {
        for (const Node& child : parent.children) {
            const Node* selector = child.type == NodeType::StyleBlock
                ? child.child(NodeType::StyleSelector)
                : nullptr;
            const Node* kind = selector ? selector->child(NodeType::ElementKind) : nullptr;
            if (kind && src.substr(kind->from, kind->to - kind->from) == name) {
                drop(span_of(child));
            }
        }
    };
    drop_blocks(parsed.tree.root, [&](const Span& block) { statements.push_back(block); });
    for (const Node& child : parsed.tree.root.children) {
        if (const Node* body
            = child.type == NodeType::ThemeDef ? child.child(NodeType::ThemeBody) : nullptr) {
            drop_blocks(*body, [&](const Span& block) { edits.push_back(deletion(src, block)); });
        }
    }
    each_kind_name(parsed.tree.root, [&](const Node& kind, const Node& in) {
        if (src.substr(kind.from, kind.to - kind.from) != name || in.type == NodeType::StyleSelector
            || (in.from >= decl->from && in.to <= decl->to)) {
            return;
        }
        if (in.type == NodeType::Arrow) {
            Relationship line;
            line.bidirectional = src[in.from] == '<';
            if (base != kRelationshipBase) {
                line.kind = base;
            }
            edits.push_back({ in.from, in.to, print_arrow(line) });
        } else if (base) {
            edits.push_back({ kind.from, kind.to, *base });
        } else if (in.type == NodeType::KindBase) {
            edits.push_back(clause_deletion(src, span_of(in)));
        }
    });
    append(edits, cut_statements(src, statements));
    return merge_edits(std::move(edits));
}

Plan plan_rename_kind(std::string_view src, const ParseResult& parsed, const op::RenameKind& o)
{
    const auto index = kind_index(parsed, o.name);
    if (!index) {
        return std::nullopt;
    }
    const Span& name = parsed.source_map.kinds[*index].name;
    std::vector<TextEdit> edits { { name.from, name.to, o.to } };
    each_kind_name(parsed.tree.root, [&](const Node& kind, const Node&) {
        if (src.substr(kind.from, kind.to - kind.from) == o.name) {
            edits.push_back({ kind.from, kind.to, o.to });
        }
    });
    return edits;
}

/// What stands between the entry at `at` and one written before it: a new line with the same
/// indentation, or a space when something is before it on its line.
static std::string gap_before(std::string_view src, Span at)
{
    const std::size_t start = line_start(src, at.from);
    const std::string_view lead = src.substr(start, at.from - start);
    if (lead.find_first_not_of(" \t") != std::string_view::npos) {
        return " ";
    }
    return (start > 1 && src[start - 2] == '\r' ? "\r\n" : "\n") + std::string(lead);
}

/// The options a compartment is declared with, as its block writes them.
static std::vector<std::pair<std::string_view, std::string>> written_options(
    const CompartmentDef& def)
{
    std::vector<std::pair<std::string_view, std::string>> out;
    if (def.keep_empty) {
        out.emplace_back("keepEmpty", *def.keep_empty ? "true" : "false");
    }
    if (def.corner) {
        out.emplace_back("placement", "corner");
    }
    return out;
}

/// Edits that turn a compartment's declaration from `was` into `now`, each part where it is
/// written, so that comments between them stay. False when the text has no such part.
static bool edit_compartment(std::string_view src, const Node& decl, const CompartmentDef& was,
    const CompartmentDef& now, std::vector<TextEdit>& edits)
{
    const Node* name = decl.child(NodeType::Name);
    const Node* title = decl.child(NodeType::Label);
    const Node* body = decl.child(NodeType::StyleBody);
    if (!name || (was.title && !title)) {
        return false;
    }
    std::string after_name; // the title, and the options when there is no title before them
    if (was.name != now.name) {
        edits.push_back({ name->from, name->to, now.name });
    }
    if (was.title != now.title) {
        if (!now.title) {
            edits.push_back(clause_deletion(src, { title->from, title->to }));
        } else if (title) {
            edits.push_back({ title->from, title->to, quote(*now.title) });
        } else {
            after_name = " " + quote(*now.title);
        }
    }
    const auto options = written_options(now);
    if (options != written_options(was)) {
        std::vector<std::string> added;
        for (const auto& [key, value] : options) {
            added.push_back(std::string(key) + " " + value);
        }
        if (!body) {
            const std::string block = " { " + join(added, " ") + " }";
            if (title && now.title) {
                edits.push_back({ title->to, title->to, block });
            } else {
                after_name += block;
            }
        } else {
            for (const Node& entry : body->children) {
                const Node* key
                    = entry.type == NodeType::StyleDecl ? entry.child(NodeType::Name) : nullptr;
                if (!key) {
                    continue;
                }
                const std::string_view word = src.substr(key->from, key->to - key->from);
                const auto option = std::ranges::find_if(
                    options, [&](const auto& written) { return written.first == word; });
                if (option != options.end()) {
                    const std::string text = std::string(word) + " " + option->second;
                    std::erase(added, text);
                    edits.push_back({ entry.from, entry.to, text });
                } else if (word == "keepEmpty" || word == "placement") {
                    edits.push_back(deletion(src, { entry.from, entry.to }));
                }
            }
            if (!added.empty()) {
                append(edits, append_entries(src, { body->from, body->to }, added));
            } else if (options.empty()
                && src.substr(body->from, body->to - body->from).find('/')
                    == std::string_view::npos) {
                std::erase_if(edits,
                    [&](const TextEdit& e) { return e.from >= body->from && e.to <= body->to; });
                edits.push_back(clause_deletion(src, { body->from, body->to }));
            }
        }
    }
    if (!after_name.empty()) {
        edits.push_back({ name->to, name->to, after_name });
    }
    return true;
}

Plan plan_update_kind(std::string_view src, const ParseResult& parsed, const KindDef& after)
{
    const auto index = kind_index(parsed, after.name);
    const Node* decl = index ? kind_node(parsed, *index) : nullptr;
    const Node* body = decl ? decl->child(NodeType::KindBody) : nullptr;
    if (!body) {
        return std::nullopt;
    }
    const KindSource& ks = parsed.source_map.kinds[*index];
    const KindDef& before = parsed.model.kinds[*index];
    std::vector<TextEdit> edits;
    std::vector<std::string> added;
    if (before.base != after.base) {
        const Node* base = decl->child(NodeType::KindBase);
        if (!after.base) {
            if (!base) {
                return std::nullopt;
            }
            edits.push_back(clause_deletion(src, { base->from, base->to }));
        } else if (ks.base) {
            edits.push_back({ ks.base->from, ks.base->to, *after.base });
        } else {
            edits.push_back({ ks.name.to, ks.name.to, " = " + *after.base });
        }
    }
    if (before.shape != after.shape) {
        if (after.shape && ks.shape) {
            edits.push_back({ ks.shape->from, ks.shape->to, *after.shape });
        } else if (after.shape) {
            added.push_back("shape " + *after.shape);
        } else {
            for (const Node& item : body->children) {
                const Node* key
                    = item.type == NodeType::StyleDecl ? item.child(NodeType::Name) : nullptr;
                if (item.type == NodeType::Shape
                    || (key && src.substr(key->from, key->to - key->from) == "shape")) {
                    edits.push_back(deletion(src, { item.from, item.to }));
                }
            }
        }
    }
    // The compartments that stay keep their order: another one is not written here.
    if (ks.compartments.size() != before.compartments.size()) {
        return std::nullopt;
    }
    const auto in = [](const std::vector<CompartmentDef>& defs, const CompartmentDef& c) {
        return std::ranges::find(defs, c.name, &CompartmentDef::name) != defs.end();
    };
    auto now = after.compartments.begin();
    const auto end = after.compartments.end();
    for (std::size_t i = 0; i < before.compartments.size(); ++i) {
        const CompartmentDef& was = before.compartments[i];
        const Span at = ks.compartments[i];
        const bool stays = in(after.compartments, was);
        for (; stays && now != end && !in(before.compartments, *now); ++now) {
            edits.push_back(
                { at.from, at.from, print_compartment_def(*now) + gap_before(src, at) });
        }
        if (!stays && (now == end || in(before.compartments, *now))) {
            edits.push_back(deletion(src, at));
            continue;
        }
        if (stays && (now == end || now->name != was.name)) {
            return std::nullopt;
        }
        // The same one, or a new one in the place of one that goes: a new name.
        if (*now != was) {
            const auto node = std::ranges::find(body->children, at.from, &Node::from);
            if (node == body->children.end() || !edit_compartment(src, *node, was, *now, edits)) {
                return std::nullopt;
            }
        }
        ++now;
    }
    for (; now != end; ++now) {
        added.push_back(print_compartment_def(*now));
    }
    std::vector<EntrySource> entries;
    for (const EntrySource& entry : ks.entries) {
        if (before.style.find(entry.key) || after.style.find(entry.key)) {
            entries.push_back(entry); // the others say nothing the kind takes as its look
        }
    }
    patch_entries(src, entries, before.style, after.style, edits, added);
    if (!added.empty()) {
        append(edits, append_entries(src, ks.body, added));
    }
    return merge_edits(std::move(edits));
}

} // namespace dd::dsl::patching
