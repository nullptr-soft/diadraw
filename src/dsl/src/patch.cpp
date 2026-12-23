// Port of packages/dsl/src/patch.ts: an operation written into the text as edits. Here are the
// text helpers, the plan of each operation (dispatching to patch_*.cpp), runs of operations and
// the public entry points.

#include "diadraw/dsl/patch.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/overloaded.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"

#include "patching.hpp"

namespace dd::dsl {

namespace patching {

    std::size_t line_start(std::string_view src, std::size_t pos)
    {
        // src.lastIndexOf('\n', pos - 1) + 1; a negative fromIndex searches from 0 in JavaScript.
        if (src.empty()) {
            return 0;
        }
        auto i = src.rfind('\n', pos == 0 ? 0 : pos - 1);
        return i == std::string_view::npos ? 0 : i + 1;
    }

    std::size_t line_end(std::string_view src, std::size_t pos)
    {
        auto i = src.find('\n', pos);
        return i == std::string_view::npos ? src.size() : i;
    }

    std::string indent_of(std::string_view src, std::size_t pos)
    {
        std::size_t start = line_start(src, pos);
        std::size_t end = start;
        while (end < src.size() && (src[end] == ' ' || src[end] == '\t')) {
            ++end;
        }
        return std::string(src.substr(start, end - start));
    }

    bool blank_or_comment(std::string_view s)
    {
        std::size_t i = 0;
        std::size_t len = 0;
        while (i < s.size() && is_js_space(s, i, &len)) {
            i += len;
        }
        return i == s.size() || s.compare(i, 2, "//") == 0;
    }

    namespace {

        /// Whether `s` holds nothing but blanks, `// line` and `/* block */` comments.
        bool blanks_and_comments(std::string_view s)
        {
            std::size_t i = 0;
            std::size_t len = 0;
            while (i < s.size()) {
                if (is_js_space(s, i, &len)) {
                    i += len;
                } else if (s.compare(i, 2, "//") == 0) {
                    const std::size_t eol = s.find('\n', i);
                    i = eol == std::string_view::npos ? s.size() : eol + 1;
                } else if (s.compare(i, 2, "/*") == 0) {
                    const std::size_t end = s.find("*/", i + 2);
                    if (end == std::string_view::npos) {
                        return false;
                    }
                    i = end + 2;
                } else {
                    return false;
                }
            }
            return true;
        }

    } // namespace

    TextEdit deletion(std::string_view src, Span span)
    {
        std::size_t ls = line_start(src, span.from);
        std::size_t le = line_end(src, span.to);
        auto before = src.substr(ls, span.from - ls);
        auto after = src.substr(span.to, le - span.to);
        if (trim(before).empty() && blank_or_comment(after)) {
            return { u32(ls), u32(std::min(le + 1, src.size())), "" };
        }
        if (span.to < src.size() && src[span.to] == ' ') {
            return { span.from, span.to + 1, "" };
        }
        if (span.from > 0 && src[span.from - 1] == ' ') {
            return { span.from - 1, span.to, "" };
        }
        return { span.from, span.to, "" };
    }

    std::vector<TextEdit> merge_edits(std::vector<TextEdit> edits)
    {
        std::stable_sort(edits.begin(), edits.end(), [](const TextEdit& a, const TextEdit& b) {
            return a.from != b.from ? a.from < b.from : a.to > b.to;
        });
        std::vector<TextEdit> out;
        for (auto& e : edits) {
            if (!out.empty() && e.from <= out.back().to && out.back().insert.empty()
                && e.insert.empty()) {
                out.back().to = std::max(out.back().to, e.to);
            } else {
                out.push_back(std::move(e));
            }
        }
        return out;
    }

    TextEdit insert_into_body(std::string_view src, Span body, const std::string& statement)
    {
        std::size_t close = body.to - 1;
        std::size_t ls = line_start(src, close);
        if (trim(src.substr(ls, close - ls)).empty() && ls > body.from) {
            std::string indent = indent_of(src, close) + std::string(kBodyIndent);
            auto lines = split_lines(statement);
            for (auto& l : lines) {
                if (!l.empty()) {
                    l = indent + l;
                }
            }
            return { u32(ls), u32(ls), join(lines, "\n") + "\n" };
        }
        if (statement.find('\n') != std::string::npos) {
            // Turn a one-line body into a multi-line one.
            std::string indent = indent_of(src, body.from);
            auto inner = trim(src.substr(body.from + 1, close - body.from - 1));
            std::vector<std::string> lines;
            if (!inner.empty()) {
                lines.emplace_back(inner);
            }
            for (auto& l : split_lines(statement)) {
                lines.push_back(std::move(l));
            }
            for (auto& l : lines) {
                if (!l.empty()) {
                    l = indent + std::string(kBodyIndent) + l;
                }
            }
            return { body.from, body.to, "{\n" + join(lines, "\n") + "\n" + indent + "}" };
        }
        std::string pad = close > 0 && src[close - 1] == ' ' ? "" : " ";
        return { u32(close), u32(close), pad + statement + " " };
    }

    TextEdit insert_top_level(
        std::string_view src, const ParseResult& parsed, const std::string& statement)
    {
        if (parsed.source_map.model) {
            return insert_into_body(src, *parsed.source_map.model, statement);
        }
        auto lines = split_lines(statement);
        for (auto& l : lines) {
            if (!l.empty()) {
                l = std::string(kBodyIndent) + l;
            }
        }
        return { 0, 0,
            "model {\n" + join(lines, "\n") + "\n}\n" + (trim(src).empty() ? "" : "\n") };
    }

    TextEdit statement_deletion(std::string_view src, Span span)
    {
        TextEdit e = deletion(src, span);
        bool whole_lines = (e.from == 0 || src[e.from - 1] == '\n')
            && (e.to == src.size() || src[e.to - 1] == '\n');
        if (!whole_lines || e.from == e.to) {
            return e;
        }
        bool blank_before = e.from == 0 || (e.from >= 2 && src[e.from - 2] == '\n');
        bool blank_after = e.to == src.size() || src[e.to] == '\n';
        if (blank_before && blank_after) {
            if (e.to < src.size()) {
                ++e.to;
            } else if (e.from > 0) {
                --e.from;
            }
        }
        return e;
    }

    std::size_t comments_above(std::string_view src, std::size_t ls)
    {
        while (ls > 0) {
            const std::size_t above = line_start(src, ls - 1);
            const std::string_view line = trim(src.substr(above, ls - 1 - above));
            if (line.starts_with("//")) {
                ls = above;
                continue;
            }
            if (!line.ends_with("*/")) {
                break;
            }
            const std::size_t close = src.rfind("*/", ls - 1);
            const std::size_t open = src.rfind("/*", close);
            // The block that ends this line: no `*/` between its `/*` and the line's (a `//`
            // comment that happens to end in `*/` is code's).
            if (open == std::string_view::npos || src.find("*/", open + 2) != close) {
                break;
            }
            const std::size_t from = line_start(src, open);
            if (!trim(src.substr(from, open - from)).empty()) {
                break;
            }
            ls = from;
        }
        return ls;
    }

    namespace {

        Plan plan(std::string_view src, const ParseResult& parsed, const Operation& operation)
        {
            const auto& map = parsed.source_map;
            using Edits = std::vector<TextEdit>;
            return std::visit(
                overloaded {
                    [&](const op::AddElement& o) -> Plan {
                        return plan_add_element(src, parsed, o.element);
                    },
                    [&](const op::RemoveElement& o) -> Plan {
                        return plan_remove_element(src, parsed, o.id);
                    },
                    [&](const op::RenameElement& o) -> Plan {
                        auto el = map.elements.find(o.id);
                        if (el == map.elements.end()) {
                            return std::nullopt;
                        }
                        if (el->second.label) {
                            return Edits { { el->second.label->from, el->second.label->to,
                                quote(o.name) } };
                        }
                        return Edits { { el->second.kind.to, el->second.kind.to,
                            " " + quote(o.name) } };
                    },
                    [&](const op::ChangeElementId& o) -> Plan {
                        return plan_change_element_id(src, parsed, o);
                    },
                    [&](const op::MoveElement& o) -> Plan {
                        return plan_move_element(src, parsed, o);
                    },
                    [&](const op::UpdateElement& o) -> Plan {
                        return plan_update_element(src, parsed, o.element);
                    },
                    [&](const op::AddRelationship& o) -> Plan {
                        return Edits {
                            insert_top_level(
                                src, parsed, print_relationship(o.relationship, "", &parsed.model))
                        }; // re-indented there
                    },
                    [&](const op::RemoveRelationship& o) -> Plan {
                        auto r = map.relationships.find(o.id);
                        if (r == map.relationships.end()) {
                            return std::nullopt;
                        }
                        // The lines on it go too, and what hangs from it stays: printed again.
                        if (named_by(parsed.model, o.id)) {
                            return std::nullopt;
                        }
                        std::vector<TextEdit> edits { deletion(src, r->second.decl) };
                        // A block of a name an element has too stays with the element.
                        if (!map.elements.count(o.id)) {
                            for (const Span& block : rules_naming(parsed, { o.id })) {
                                edits.push_back(deletion(src, block));
                            }
                        }
                        for (const auto& [view_id, vs] : map.views) {
                            const View* view = parsed.model.views.find(view_id);
                            if (!view) {
                                continue;
                            }
                            for (std::size_t i = 0; i < view->hints.size() && i < vs.hints.size();
                                ++i) {
                                const RelationshipId* line = hint_line(view->hints[i]);
                                if (line && *line == o.id) {
                                    edits.push_back(deletion(src, vs.hints[i]));
                                }
                            }
                        }
                        // The lines after it between the same ends move up a number.
                        if (!renumber_routes_by_ends(parsed, nullptr, o.id, edits)) {
                            return std::nullopt;
                        }
                        return merge_edits(std::move(edits));
                    },
                    [&](const op::ReconnectRelationship& o) -> Plan {
                        return plan_reconnect(parsed, o);
                    },
                    [&](const op::SetRelationshipLabel& o) -> Plan {
                        auto r = map.relationships.find(o.id);
                        if (r == map.relationships.end()) {
                            return std::nullopt;
                        }
                        const auto& rs = r->second;
                        if (!o.label) {
                            if (!rs.label) {
                                return Edits { };
                            }
                            return Edits { { rs.target.to, rs.label->to, "" } };
                        }
                        if (rs.label) {
                            return Edits { { rs.label->from, rs.label->to, quote(*o.label) } };
                        }
                        return Edits { { rs.target.to, rs.target.to, " " + quote(*o.label) } };
                    },
                    [&](const op::UpdateRelationship& o) -> Plan {
                        return plan_update_relationship(src, parsed, o.relationship);
                    },
                    [&](const op::RenameRelationships& o) -> Plan {
                        return plan_rename_relationships(parsed, o);
                    },
                    [&](const op::AddView& o) -> Plan {
                        auto trimmed = trim_end(src);
                        return Edits { { u32(trimmed.size()), u32(src.size()),
                            "\n\n" + print_view(o.view, parsed.model) + "\n" } };
                    },
                    [&](const op::RemoveView& o) -> Plan {
                        auto v = map.views.find(o.id);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        return Edits { deletion(src, v->second.decl) };
                    },
                    [&](const op::RenameView& o) -> Plan {
                        auto v = map.views.find(o.id);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        return Edits { { v->second.name.from, v->second.name.to, o.to } };
                    },
                    [&](const op::ReplaceView& o) -> Plan {
                        auto v = map.views.find(o.view.id);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        return Edits { { v->second.decl.from, v->second.decl.to,
                            print_view(o.view, parsed.model) } };
                    },
                    [&](const op::AddScenario& o) -> Plan {
                        // A top-level one goes at the end of the model block; one in an element is
                        // reprinted.
                        auto dot = o.scenario.id.rfind('.');
                        if (dot != std::string::npos) {
                            return std::nullopt;
                        }
                        if (!map.model) {
                            return std::nullopt;
                        }
                        return Edits { insert_into_body(
                            src, *map.model, print_scenario(o.scenario, 0)) };
                    },
                    [&](const op::RemoveScenario& o) -> Plan {
                        auto s = map.scenarios.find(o.id);
                        if (s == map.scenarios.end()) {
                            return std::nullopt;
                        }
                        std::vector<TextEdit> edits { deletion(src, s->second.decl) };
                        for (const auto& v : parsed.model.views) {
                            if (v.scenario && *v.scenario == o.id) {
                                auto vs = map.views.find(v.id);
                                if (vs == map.views.end()) {
                                    return std::nullopt;
                                }
                                edits.push_back(deletion(src, vs->second.decl));
                            }
                        }
                        return merge_edits(std::move(edits));
                    },
                    [&](const op::ReplaceScenario& o) -> Plan {
                        auto s = map.scenarios.find(o.scenario.id);
                        if (s == map.scenarios.end()) {
                            return std::nullopt;
                        }
                        // Printed flush left, then each further line at the declaration's own
                        // indent.
                        std::string indent = indent_of(src, s->second.decl.from);
                        auto lines = split_lines(print_scenario(o.scenario, 0, &parsed.model));
                        for (std::size_t i = 1; i < lines.size(); ++i) {
                            if (!lines[i].empty()) {
                                lines[i] = indent + lines[i];
                            }
                        }
                        return Edits { { s->second.decl.from, s->second.decl.to,
                            join(lines, "\n") } };
                    },
                    [&](const op::SetLayout& o) -> Plan {
                        auto v = map.views.find(o.view);
                        const View* view = parsed.model.views.find(o.view);
                        if (v == map.views.end() || !view) {
                            return std::nullopt;
                        }
                        View changed = *view;
                        changed.layout = o.layout;
                        std::string text = print_layout(changed);
                        if (v->second.layout) {
                            return Edits { { v->second.layout->from, v->second.layout->to, text } };
                        }
                        return Edits { insert_into_body(src, v->second.body, text) };
                    },
                    [&](const op::AddHint& o) -> Plan {
                        auto v = map.views.find(o.view);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        const auto& vs = v->second;
                        std::string text = print_hint(o.hint, parsed.model);
                        std::size_t index = o.index.value_or(vs.hints.size());
                        if (index >= vs.hints.size()) {
                            return Edits { insert_into_body(src, vs.body, text) };
                        }
                        const Span& next = vs.hints[index];
                        std::size_t ls = line_start(src, next.from);
                        if (trim(src.substr(ls, next.from - ls)).empty()) {
                            return Edits { { u32(ls), u32(ls),
                                indent_of(src, next.from) + text + "\n" } };
                        }
                        return Edits { { next.from, next.from, text + " " } };
                    },
                    [&](const op::RemoveHint& o) -> Plan {
                        auto v = map.views.find(o.view);
                        if (v == map.views.end() || o.index >= v->second.hints.size()) {
                            return std::nullopt;
                        }
                        return Edits { deletion(src, v->second.hints[o.index]) };
                    },
                    [&](const op::ReplaceHint& o) -> Plan {
                        auto v = map.views.find(o.view);
                        const View* view = parsed.model.views.find(o.view);
                        if (v == map.views.end() || !view || o.index >= v->second.hints.size()
                            || o.index >= view->hints.size()) {
                            return std::nullopt;
                        }
                        const Span& span = v->second.hints[o.index];
                        auto ref = v->second.routes.find(o.index);
                        const std::optional<Span> written = ref == v->second.routes.end()
                            ? std::nullopt
                            : std::optional<Span>(ref->second.ref);
                        return Edits { { span.from, span.to,
                            replacement_hint(
                                src, span, view->hints[o.index], o.hint, parsed.model, written) } };
                    },
                    [&](const op::AddDecoration& o) -> Plan {
                        auto v = map.views.find(o.view);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        const auto& vs = v->second;
                        std::string text = print_decoration(o.decoration);
                        std::size_t index = o.index.value_or(vs.decorations.size());
                        if (index >= vs.decorations.size()) {
                            return Edits { insert_into_body(src, vs.body, text) };
                        }
                        const Span& next = vs.decorations[index];
                        std::size_t ls = line_start(src, next.from);
                        if (!trim(src.substr(ls, next.from - ls)).empty()) {
                            return std::nullopt;
                        }
                        // Above the comment lines that describe the decoration it goes in front of.
                        const std::string indent = indent_of(src, next.from);
                        ls = comments_above(src, ls);
                        return Edits { { u32(ls), u32(ls), indent + text + "\n" } };
                    },
                    [&](const op::RemoveDecoration& o) -> Plan {
                        auto v = map.views.find(o.view);
                        if (v == map.views.end() || o.index >= v->second.decorations.size()) {
                            return std::nullopt;
                        }
                        return Edits { deletion(src, v->second.decorations[o.index]) };
                    },
                    [&](const op::ReplaceDecoration& o) -> Plan {
                        auto v = map.views.find(o.view);
                        const View* view = parsed.model.views.find(o.view);
                        if (v == map.views.end() || !view || o.index >= v->second.decorations.size()
                            || o.index >= view->decorations.size()) {
                            return std::nullopt;
                        }
                        const Span& span = v->second.decorations[o.index];
                        const Decoration& before = view->decorations[o.index];
                        const Decoration& after = o.decoration;
                        const Span* look = nullptr;
                        for (const Span& l : v->second.decoration_looks) {
                            if (l.from >= span.from && l.to <= span.to) {
                                look = &l;
                            }
                        }
                        Decoration bare = after;
                        bare.style.reset();
                        const std::string bare_text = print_decoration(bare);
                        std::string head = bare_text;
                        // An anchor that stays is kept as written (`below db` in a view of `shop`
                        // is not rewritten `below shop.db`): the part after the name and text,
                        // which print as before.
                        auto anchorless = [](Decoration d) {
                            d.placement.reset();
                            d.reference.reset();
                            d.around.clear();
                            d.at.reset();
                            d.width.reset();
                            d.height.reset();
                            d.style.reset();
                            return d;
                        };
                        const bool same_anchor = before.placement == after.placement
                            && before.reference == after.reference && before.around == after.around
                            && before.at == after.at && before.width == after.width
                            && before.height == after.height;
                        if (same_anchor && (before.reference || !before.around.empty())) {
                            const std::string_view written = trim(
                                src.substr(span.from, (look ? look->from : span.to) - span.from));
                            const std::string prefix = print_decoration(anchorless(before));
                            if (written.starts_with(prefix) && written.size() > prefix.size()
                                && written[prefix.size()] == ' ') {
                                head = print_decoration(anchorless(after))
                                    + std::string(written.substr(prefix.size()));
                            }
                        }
                        // With the same look, only the part before it is rewritten, so the look
                        // stays as written (its layout and its comments).
                        if (look && before.style == after.style) {
                            return Edits { { span.from, look->from, head + " " } };
                        }
                        // The printer writes a decoration's head, then its look: the look is what
                        // follows the look-less print. (Were that ever not so, the decoration is
                        // printed whole.)
                        const std::string whole = print_decoration(after);
                        if (!whole.starts_with(bare_text)) {
                            return Edits { { span.from, span.to, whole } };
                        }
                        return Edits { { span.from, span.to,
                            head + whole.substr(bare_text.size()) } };
                    },
                    [&](const op::UseLibrary& o) -> Plan {
                        // After the last `use`, or at the top of the file.
                        std::vector<Span> spans;
                        for (const auto& [_, s] : map.libraries) {
                            spans.push_back(s);
                        }
                        std::stable_sort(spans.begin(), spans.end(),
                            [](const Span& a, const Span& b) { return a.from < b.from; });
                        std::size_t index = o.index.value_or(spans.size());
                        std::string line = print_use(o.use);
                        if (index < spans.size()) {
                            auto at = u32(line_start(src, spans[index].from));
                            return Edits { { at, at, line + "\n" } };
                        }
                        if (!spans.empty()) {
                            return Edits { { spans.back().to, spans.back().to, "\n" + line } };
                        }
                        return Edits { { 0, 0, line + "\n\n" } };
                    },
                    [&](const op::UnuseLibrary& o) -> Plan {
                        auto use = map.libraries.find(o.alias);
                        if (use == map.libraries.end()) {
                            return std::nullopt;
                        }
                        return Edits { deletion(src, use->second) };
                    },
                    [&](const op::AddStyleRule& o) -> Plan {
                        return plan_add_style(src, parsed, o.rule, o.index);
                    },
                    [&](const op::RemoveStyleRule& o) -> Plan {
                        if (map.styles.size() != parsed.model.styles.size()
                            || o.index >= map.styles.size()) {
                            return std::nullopt;
                        }
                        return Edits { statement_deletion(src, map.styles[o.index].decl) };
                    },
                    [&](const op::UpdateStyleRule& o) -> Plan {
                        return plan_update_style(src, parsed, o.index, o.rule);
                    },
                    [&](const op::SetTheme& o) -> Plan { return plan_set_theme(src, parsed, o); },
                    [&](const op::SetNotation& o) -> Plan {
                        return plan_set_notation(src, parsed, o);
                    },
                    [&](const op::AddTheme& o) -> Plan {
                        return plan_add_theme(src, parsed, o.theme, o.index);
                    },
                    [&](const op::RemoveTheme& o) -> Plan {
                        auto index = theme_index(parsed, o.name);
                        if (!index) {
                            return std::nullopt;
                        }
                        return Edits { statement_deletion(src, map.themes[*index].decl) };
                    },
                    [&](const op::UpdateTheme& o) -> Plan {
                        return plan_update_theme(src, parsed, o.theme);
                    },
                    [&](const op::AddGroup&) -> Plan { return std::nullopt; },
                    [&](const op::RemoveGroup& o) -> Plan {
                        // An emptied group block goes with its lines, comments in it too, as an
                        // element's body does. A statement still written in it (a line) leaves it
                        // to the printer: unwrapping the block around what stays is a follow-up.
                        auto g = map.groups.find(o.id);
                        if (g == map.groups.end() || g->second.body.to < g->second.body.from + 2) {
                            return std::nullopt;
                        }
                        const Span body = g->second.body;
                        if (!blanks_and_comments(
                                src.substr(body.from + 1, body.to - body.from - 2))) {
                            return std::nullopt;
                        }
                        return Edits { deletion(src, g->second.decl) };
                    },
                    [&](const op::Batch&) -> Plan { return std::nullopt; },
                },
                static_cast<const Operation::variant&>(operation));
        }

        std::size_t error_count(const ParseResult& r)
        {
            return static_cast<std::size_t>(
                std::count_if(r.diagnostics.begin(), r.diagnostics.end(),
                    [](const Diagnostic& d) { return d.severity == Severity::Error; }));
        }

        /// The end of a run of removals of one view's hints or decorations (`Removal`) from `i`,
        /// each at a lower index than the one before, so each still names what it named in the
        /// first parse.
        template <class Removal>
        std::size_t falling_removals(
            const std::vector<Operation>& steps, std::size_t i, const Removal& first)
        {
            std::size_t end = i + 1;
            for (std::size_t last = first.index; end < steps.size(); ++end) {
                const auto* next = std::get_if<Removal>(&steps[end]);
                if (!next || next->view != first.view || next->index >= last) {
                    break;
                }
                last = next->index;
            }
            return end;
        }

        /// Deletes `spans` (in any order): spans with only blanks between them on one line go as
        /// one, so `deletion` sees what the line holds once they are all gone, and a line of
        /// nothing but removed spans goes whole. (Lines of removed spans each go whole anyway, and
        /// `merge_edits` joins those deletions.)
        Plan delete_spans(std::string_view src, std::vector<Span> spans)
        {
            std::sort(spans.begin(), spans.end(),
                [](const Span& a, const Span& b) { return a.from < b.from; });
            std::vector<Span> groups;
            for (const Span& span : spans) {
                if (!groups.empty()) {
                    auto gap = src.substr(groups.back().to, span.from - groups.back().to);
                    if (gap.find('\n') == std::string_view::npos && trim(gap).empty()) {
                        groups.back().to = span.to;
                        continue;
                    }
                }
                groups.push_back(span);
            }
            std::vector<TextEdit> edits;
            edits.reserve(groups.size());
            for (const Span& group : groups) {
                edits.push_back(deletion(src, group));
            }
            return merge_edits(std::move(edits));
        }

        /// Where the run of steps from `i` that can be planned against one parse ends (a group move
        /// or a delete makes such runs): rewrites of different hints (every hint keeps its place),
        /// removals of one view's hints, or of its decorations, in falling order (each index still
        /// names what it named before the run), and hints appended to one view. Any other step is a
        /// run of its own.
        std::size_t run_end(const std::vector<Operation>& steps, std::size_t i)
        {
            std::size_t end = i + 1;
            if (const auto* first = std::get_if<op::ReplaceHint>(&steps[i])) {
                std::set<std::pair<std::string_view, std::size_t>> seen { { first->view,
                    first->index } };
                for (; end < steps.size(); ++end) {
                    const auto* next = std::get_if<op::ReplaceHint>(&steps[end]);
                    if (!next || !seen.insert({ next->view, next->index }).second) {
                        break;
                    }
                }
            } else if (const auto* removal = std::get_if<op::RemoveHint>(&steps[i])) {
                end = falling_removals(steps, i, *removal);
            } else if (const auto* gone = std::get_if<op::RemoveDecoration>(&steps[i])) {
                end = falling_removals(steps, i, *gone);
            } else if (const auto* add = std::get_if<op::AddHint>(&steps[i]); add && !add->index) {
                for (; end < steps.size(); ++end) {
                    const auto* next = std::get_if<op::AddHint>(&steps[end]);
                    if (!next || next->index || next->view != add->view) {
                        break;
                    }
                }
            }
            return end;
        }

        /// The edits of steps [i, end), a run `run_end` found, planned against one parse. A run of
        /// more than one step is all rewrites, all removals (of hints or of decorations) in falling
        /// order, or all appends without an index.
        Plan plan_run(std::string_view src, const ParseResult& parsed,
            const std::vector<Operation>& steps, std::size_t i, std::size_t end)
        {
            if (end == i + 1) {
                return plan(src, parsed, steps[i]);
            }
            if (const auto* removal = std::get_if<op::RemoveHint>(&steps[i])) {
                auto v = parsed.source_map.views.find(removal->view);
                if (v == parsed.source_map.views.end()
                    || removal->index >= v->second.hints.size()) {
                    return std::nullopt;
                }
                std::vector<Span> spans;
                spans.reserve(end - i);
                for (std::size_t s = i; s < end; ++s) {
                    spans.push_back(v->second.hints[std::get<op::RemoveHint>(steps[s]).index]);
                }
                return delete_spans(src, std::move(spans));
            }
            if (const auto* removal = std::get_if<op::RemoveDecoration>(&steps[i])) {
                // The first removal has the highest index of the run.
                auto v = parsed.source_map.views.find(removal->view);
                if (v == parsed.source_map.views.end()
                    || removal->index >= v->second.decorations.size()) {
                    return std::nullopt;
                }
                std::vector<Span> spans;
                spans.reserve(end - i);
                for (std::size_t s = i; s < end; ++s) {
                    spans.push_back(
                        v->second.decorations[std::get<op::RemoveDecoration>(steps[s]).index]);
                }
                return delete_spans(src, std::move(spans));
            }
            if (const auto* add = std::get_if<op::AddHint>(&steps[i])) {
                auto v = parsed.source_map.views.find(add->view);
                if (v == parsed.source_map.views.end()) {
                    return std::nullopt;
                }
                std::vector<std::string> lines;
                lines.reserve(end - i);
                // Worked out once for all the routes added, when one is by its ends.
                bool by_ends = false;
                for (std::size_t s = i; s < end && !by_ends; ++s) {
                    const RelationshipId* line = hint_line(std::get<op::AddHint>(steps[s]).hint);
                    by_ends = line && !is_identifier(*line);
                }
                const RouteNumbers numbers = by_ends ? RouteNumbers(parsed.model) : RouteNumbers();
                for (std::size_t s = i; s < end; ++s) {
                    lines.push_back(
                        print_hint(std::get<op::AddHint>(steps[s]).hint, parsed.model, numbers));
                }
                return std::vector<TextEdit> { insert_into_body(
                    src, v->second.body, join(lines, "\n")) };
            }
            std::vector<TextEdit> edits;
            for (std::size_t s = i; s < end; ++s) {
                auto step = plan(src, parsed, steps[s]);
                if (!step) {
                    return std::nullopt;
                }
                edits.insert(edits.end(), std::make_move_iterator(step->begin()),
                    std::make_move_iterator(step->end()));
            }
            return edits;
        }

        /// `spans` (in source order) where they stand once `edits` (non-overlapping, against the
        /// same text) are applied; a span an edit touches is gone.
        std::vector<Span> shifted(std::vector<Span> spans, std::vector<TextEdit> edits)
        {
            std::sort(edits.begin(), edits.end(),
                [](const TextEdit& a, const TextEdit& b) { return a.from < b.from; });
            std::vector<Span> out;
            out.reserve(spans.size());
            std::size_t e = 0;
            std::int64_t delta = 0;
            for (const Span& s : spans) {
                // The edits wholly before the span move it; one that reaches into it removes it.
                while (e < edits.size() && edits[e].to <= s.from) {
                    delta += static_cast<std::int64_t>(edits[e].insert.size())
                        - (edits[e].to - edits[e].from);
                    ++e;
                }
                bool touched = false;
                for (std::size_t k = e; k < edits.size() && edits[k].from <= s.to; ++k) {
                    if (edits[k].from < s.to && edits[k].to > s.from) {
                        touched = true;
                    }
                }
                if (touched) {
                    continue;
                }
                out.push_back({ static_cast<std::uint32_t>(s.from + delta),
                    static_cast<std::uint32_t>(s.to + delta) });
            }
            return out;
        }

        /// Edits that let every route and connector of a line `routed` find it, where a step left
        /// its ends joining other lines too (`a -> b #2`, as a step writes it, or `a -> b` that
        /// another line joined): a line `names` gives a name gets it in front of its declaration
        /// and in each such route; another, which its ends from its source single out, gets those
        /// (a two-way line's route written from its far end). Routes of lines the edit does not
        /// route are the text's own errors and stay. Nullopt when a line to name has no declaration
        /// in the text, or its ends cannot be written from the view.
        std::optional<std::vector<TextEdit>> name_lines_by_ends(const ParseResult& parsed,
            const op::RenameRelationships& names, const std::set<std::string, std::less<>>& routed,
            std::span<const Span> own)
        {
            std::map<std::string_view, std::string_view, std::less<>> name_of;
            for (const auto& r : names.renames) {
                if (is_identifier(r.to)) {
                    name_of.emplace(r.from, r.to);
                }
            }
            std::vector<TextEdit> edits;
            std::set<std::string_view, std::less<>> declared;
            for (const UnnamedLineRef& ref : parsed.source_map.unnamed_line_refs) {
                // An error the text had before the edit stays the text's own.
                if (std::binary_search(
                        own.begin(), own.end(), ref.ref, [](const Span& a, const Span& b) {
                            return a.from != b.from ? a.from < b.from : a.to < b.to;
                        })) {
                    continue;
                }
                auto it = name_of.find(ref.line);
                if (it == name_of.end()) {
                    if (!routed.contains(ref.line)) {
                        continue; // not a line this edit routes: the text's own error
                    }
                    if (is_identifier(ref.line)) { // a named line, by its name
                        edits.push_back({ ref.ref.from, ref.ref.to, ref.line });
                        continue;
                    }
                    const Relationship* line = parsed.model.relationships.find(ref.line);
                    if (!line || lines_between(parsed.model, *line) != 1) {
                        return std::nullopt;
                    }
                    auto from = reference_to(parsed.model, ref.scope, line->source);
                    auto to = reference_to(parsed.model, ref.scope, line->target);
                    if (!from || !to) {
                        return std::nullopt;
                    }
                    edits.push_back({ ref.ref.from, ref.ref.to, *from + " -> " + *to });
                    continue;
                }
                edits.push_back({ ref.ref.from, ref.ref.to, std::string(it->second) });
                if (!declared.insert(it->first).second) {
                    continue;
                }
                auto decl = parsed.source_map.relationships.find(it->first);
                if (decl == parsed.source_map.relationships.end() || decl->second.id) {
                    return std::nullopt;
                }
                edits.push_back({ decl->second.source.from, decl->second.source.from,
                    std::string(it->second) + " = " });
            }
            return merge_edits(std::move(edits));
        }

        bool is_continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

    } // namespace

} // namespace patching

std::string apply_edits(std::string_view source, std::vector<TextEdit> edits)
{
    std::string out(source);
    std::stable_sort(edits.begin(), edits.end(),
        [](const TextEdit& a, const TextEdit& b) { return b.from < a.from; });
    for (const auto& e : edits) {
        out.replace(e.from, e.to - e.from, e.insert);
    }
    return out;
}

std::vector<TextEdit> diff_edit(std::string_view before, std::string_view after)
{
    if (before == after) {
        return { };
    }
    std::size_t start = 0;
    while (start < before.size() && start < after.size() && before[start] == after[start]) {
        ++start;
    }
    // Never split a UTF-8 sequence: editors address characters, not bytes.
    while (start > 0 && start < before.size() && patching::is_continuation(before[start])) {
        --start;
    }
    while (start > 0 && start < after.size() && patching::is_continuation(after[start])) {
        --start;
    }
    std::size_t end_b = before.size();
    std::size_t end_a = after.size();
    while (end_b > start && end_a > start && before[end_b - 1] == after[end_a - 1]) {
        --end_b;
        --end_a;
    }
    while (end_b < before.size() && patching::is_continuation(before[end_b])) {
        ++end_b;
        ++end_a;
    }
    return { { patching::u32(start), patching::u32(end_b),
        std::string(after.substr(start, end_a - start)) } };
}

Result<SourceUpdate> update_source(std::string_view source, const Operation& op,
    const ParseResult* parsed_in, const ParseOptions& given)
{
    // Without options of its own, the edit is parsed as the text it patches was.
    const ParseOptions& options = given.libraries || !parsed_in ? given : parsed_in->options;
    ParseResult own;
    if (!parsed_in) {
        own = parse(source, options);
    }
    const ParseResult& parsed = parsed_in ? *parsed_in : own;

    auto applied = apply_operation(parsed.model, op);
    if (!applied) {
        return applied.error();
    }
    Model expected = std::move(applied->model);
    // A route or a connector that names a line among others between the same ends names it by its
    // name: the lines take one, in the model and, after the steps, in the text.
    op::RenameRelationships names = name_routed_lines(expected);
    if (!names.renames.empty() && !apply_in_place(expected, names, Inverse::Discarded)) {
        names.renames.clear();
    }
    std::vector<Operation> steps;
    if (const auto* batch = std::get_if<op::Batch>(&op)) {
        // A removal in a batch is written in steps too, worked out against the model as it is
        // there, after the steps before it. One scan first: when the model has no line on a line
        // and nothing on one (most), and no step puts one there, no step has steps, and no model is
        // kept.
        if (!named_by(parsed.model, [](std::string_view) { return true; })
            && !patching::puts_on_a_line(op)) {
            steps = batch->operations;
        } else {
            Model at
                = parsed
                      .model; // shares its values: a copy costs less than the parse each step does
            for (const auto& step : batch->operations) {
                auto cascade = patching::cascade_steps(at, step);
                // The whole batch applied above, and a batch applies step by step: so does each
                // step here.
                [[maybe_unused]] auto applied_step = apply_in_place(at, step, Inverse::Discarded);
                if (cascade) {
                    steps.insert(steps.end(), std::make_move_iterator(cascade->begin()),
                        std::make_move_iterator(cascade->end()));
                } else {
                    steps.push_back(step);
                }
            }
        }
    } else if (auto cascade = patching::cascade_steps(parsed.model, op)) {
        steps = std::move(*cascade);
    } else {
        steps.push_back(op);
    }

    std::string current(source);
    std::optional<ParseResult> current_parse;
    std::vector<TextEdit> edits;
    bool minimal = true;
    // The references by ends that were errors in the text already, where they stand after each
    // run: the text's own, which naming leaves alone.
    std::vector<Span> own_refs;
    own_refs.reserve(parsed.source_map.unnamed_line_refs.size());
    for (const auto& ref : parsed.source_map.unnamed_line_refs) {
        own_refs.push_back(ref.ref);
    }
    std::sort(own_refs.begin(), own_refs.end(), [](const Span& a, const Span& b) {
        return a.from != b.from ? a.from < b.from : a.to < b.to;
    });
    for (std::size_t i = 0; i < steps.size() && minimal;) {
        const ParseResult& base = current_parse ? *current_parse : parsed;
        // A group move's steps come in runs planned against one parse, so the text is parsed once
        // per run, not once per element.
        std::size_t end = patching::run_end(steps, i);
        auto run_edits = patching::plan_run(current, base, steps, i, end);
        if (!run_edits) {
            minimal = false;
            break;
        }
        std::vector<TextEdit> run = std::move(*run_edits);
        if (!own_refs.empty()) {
            own_refs = patching::shifted(std::move(own_refs), run);
        }
        current = apply_edits(current, run);
        current_parse = parse(current, options);
        if (steps.size() == 1) {
            edits = std::move(run);
        }
        i = end;
    }
    bool named = false;
    const ParseResult& stepped = current_parse ? *current_parse : parsed;
    if (minimal && !stepped.source_map.unnamed_line_refs.empty()) {
        // The lines the views route, by their ids before any name: a route of one that a step left
        // among others between its ends is written again.
        std::map<std::string_view, std::string_view, std::less<>> was;
        for (const auto& r : names.renames) {
            was.emplace(r.to, r.from);
        }
        std::set<std::string, std::less<>> routed;
        for (const auto& view : expected.views) {
            for (const auto& hint : view.hints) {
                if (const RelationshipId* line = hint_line(hint)) {
                    auto it = was.find(*line);
                    routed.emplace(it == was.end() ? std::string_view(*line) : it->second);
                }
            }
        }
        auto naming = patching::name_lines_by_ends(stepped, names, routed, own_refs);
        if (!naming) {
            minimal = false;
        } else if (!naming->empty()) {
            current = apply_edits(current, std::move(*naming));
            current_parse = parse(current, options);
            named = true;
        }
    }
    if (minimal) {
        if (steps.size() > 1 || named) {
            edits = diff_edit(source, current);
        }
        const ParseResult& final_parse = current_parse ? *current_parse : parsed;
        // The printer writes an `on` relative to its block, so its text cannot tell a line from an
        // element of that name: what each element is on is compared too.
        if (patching::error_count(final_parse) > patching::error_count(parsed)
            || print(final_parse.model) != print(expected)
            || !patching::same_attachments(final_parse.model, expected)
            || patching::other_memberships(final_parse.model, expected)) {
            minimal = false;
        }
    }
    if (!minimal) {
        current = print(expected);
        current_parse = parse(current, options);
        // An edit can make a group's name read as another element where a member writes it (a
        // rename or an added element that hides it): the text could not say the model, so it is
        // refused.
        if (auto why = patching::other_memberships(current_parse->model, expected)) {
            return Error { "The text could not keep this edit: " + *why };
        }
        if (auto why = patching::other_attachments(current_parse->model, expected)) {
            return Error { "The text could not keep this edit: " + *why };
        }
        edits = diff_edit(source, current);
    }
    SourceUpdate out;
    out.source = std::move(current);
    out.edits = std::move(edits);
    out.result = current_parse ? std::move(*current_parse) : parse(out.source, options);
    out.model = std::move(expected);
    out.minimal = minimal;
    out.renamed_lines = std::move(names.renames);
    return out;
}

} // namespace dd::dsl
