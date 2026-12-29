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
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/overloaded.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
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

    std::optional<std::string_view> after_on_its_line(std::string_view src, Span span)
    {
        const std::size_t ls = line_start(src, span.from);
        if (!trim(src.substr(ls, span.from - ls)).empty()) {
            return std::nullopt;
        }
        auto after = src.substr(span.to, line_end(src, span.to) - span.to);
        // A `;` there is an error of this statement alone.
        const auto stray = after.substr(0, after.find_first_not_of(" \t;")).rfind(';');
        after.remove_prefix(stray == std::string_view::npos ? 0 : stray + 1);
        return blank_or_comment(after) ? std::optional(after) : std::nullopt;
    }

    TextEdit deletion(std::string_view src, Span span)
    {
        const std::size_t ls = line_start(src, span.from);
        if (after_on_its_line(src, span)) {
            return { u32(ls), u32(std::min(line_end(src, span.to) + 1, src.size())), "" };
        }
        if (span.to < src.size() && src[span.to] == ' ') {
            return { span.from, span.to + 1, "" };
        }
        // The rest of the line keeps its place: shallower than the lines after it, it would take
        // them in.
        if (span.from > 0 && src[span.from - 1] == ' '
            && !trim(src.substr(ls, span.from - ls)).empty()) {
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

    namespace {

        /// The blanks of the least indented line of a body that starts with a token, after the line
        /// of its `{` and before `to`: no statement of the body starts shallower, so a new
        /// statement there goes on with none of them (the line rules). The body is lexed as the
        /// parser lexes it, so comments and strings are read as they are. Nothing when no line
        /// starts with a token other than a brace.
        std::optional<std::string> statement_indent(std::string_view src, Span body, std::size_t to)
        {
            const std::string_view slice = src.substr(body.from, to - body.from);
            const Lexed lexed = lex_source(slice);
            std::optional<std::string> out;
            std::size_t least = 0;
            for (const Lexeme& t : lexed.tokens) {
                const std::string_view text = slice.substr(t.from, t.to - t.from);
                if (t.from == 0 || text == "{" || text == "}"
                    || !starts_its_line(slice, lexed.comments, t.from)) {
                    continue;
                }
                const std::size_t at = body.from + t.from;
                const std::size_t width = line_indentation(src, at);
                if (!out || width < least) {
                    least = width;
                    out = std::string(line_blanks(src, at));
                }
            }
            return out;
        }

    } // namespace

    std::vector<TextEdit> insert_into_body(
        std::string_view src, Span body, const std::string& statement, Entries entries)
    {
        std::size_t close = body.to - 1;
        std::size_t ls = line_start(src, close);
        if (trim(src.substr(ls, close - ls)).empty() && ls > body.from) {
            // At the indentation of the body's least indented statement, so that the new one does
            // not read as a line of the statement above it (the line rules); one step in from the
            // `}` in an empty body.
            const std::string indent
                = statement_indent(src, body, ls)
                      .value_or(indent_of(src, close) + std::string(kBodyIndent));
            auto lines = split_lines(statement);
            for (auto& l : lines) {
                if (!l.empty()) {
                    l = indent + l;
                }
            }
            return { { u32(ls), u32(ls), join(lines, "\n") + "\n" } };
        }
        const bool holds_some = !trim(src.substr(body.from + 1, close - body.from - 1)).empty();
        if (statement.find('\n') != std::string::npos
            || (holds_some && entries == Entries::OnePerLine)) {
            std::string indent = indent_of(src, body.from);
            auto inner = trim(src.substr(body.from + 1, close - body.from - 1));
            // A body over several lines whose `}` ends its last statement's line keeps its text:
            // the new statement goes on a line of its own before the `}`, which moves to a line of
            // its own, at the indentation of the body's least indented statement.
            const bool spans_lines = inner.find('\n') != std::string_view::npos;
            const std::string inset
                = (spans_lines ? statement_indent(src, body, close) : std::nullopt)
                      .value_or(indent + std::string(kBodyIndent));
            std::vector<std::string> lines = split_lines(statement);
            for (auto& l : lines) {
                if (!l.empty()) {
                    l = inset + l;
                }
            }
            // Before the `}`, over the blanks there; the body's own text stays where it is, so an
            // edit inside it (a reference the insertion hides) does not overlap this one.
            std::size_t keep = close;
            while (keep > body.from + 1 && (src[keep - 1] == ' ' || src[keep - 1] == '\t')) {
                --keep;
            }
            if (spans_lines) {
                return { { u32(keep), u32(close), "\n" + join(lines, "\n") + "\n" + indent } };
            }
            if (inner.empty()) {
                return { { body.from, body.to, "{\n" + join(lines, "\n") + "\n" + indent + "}" } };
            }
            // Turn a one-line body into a multi-line one, a line holds one statement: its
            // statement moves to a line of its own after the `{`, and the new one goes after it.
            const auto first = u32(inner.data() - src.data());
            return { { body.from + 1, first, "\n" + inset },
                { u32(keep), u32(close), "\n" + join(lines, "\n") + "\n" + indent } };
        }
        std::string pad = close > 0 && src[close - 1] == ' ' ? "" : " ";
        return { { u32(close), u32(close), pad + statement + " " } };
    }

    std::vector<TextEdit> insert_top_level(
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
        return { { 0, 0,
            "model {\n" + join(lines, "\n") + "\n}\n" + (trim(src).empty() ? "" : "\n") } };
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

        /// The scope a view's names resolve from (View::names_from).
        std::string_view scope_of_view(const Model& model, std::string_view view)
        {
            const View* v = model.views.find(view);
            return v ? v->names_from() : std::string_view();
        }

        Plan plan(std::string_view src, const ParseResult& parsed, const Operation& operation)
        {
            const auto& map = parsed.source_map;
            auto view_scope
                = [&](std::string_view view) { return scope_of_view(parsed.model, view); };
            // How a view's decoration names an element (Printer::view_name).
            auto view_names = [&](std::string_view view) {
                return [printer = Printer(parsed.model), scope = std::string(view_scope(view))](
                           const std::string& id) { return printer.view_name(scope, id); };
            };
            // A view's decorations as the text has them, for an arrow's ends (print_decoration).
            auto view_decorations = [&](std::string_view view) -> const std::vector<Decoration>* {
                const View* v = parsed.model.views.find(view);
                return v ? &v->decorations : nullptr;
            };
            // A decoration named `name` takes a bare `name` in its view's arrows, which reads as a
            // decoration's name first: each that ends at an element is written from the top level.
            // `replacing`: the decoration it replaces, whose own text the plan rewrites.
            auto unhide_arrow_ends = [&](std::string_view view_id, const Decoration& d,
                                         std::optional<std::size_t> replacing,
                                         std::vector<TextEdit>& edits) {
                const View* view = parsed.model.views.find(view_id);
                if (!d.name || d.kind == DecorationKind::Arrow || !view) {
                    return;
                }
                for (const auto& ref : map.references) {
                    auto parts = map.parts(ref);
                    if (ref.anchor || ref.target.relationship || parts.size() != 1
                        || src.substr(parts[0].from, parts[0].to - parts[0].from) != *d.name) {
                        continue;
                    }
                    auto arrow = arrow_at(parsed, parts[0]);
                    if (arrow && arrow->view == view && arrow->index != replacing) {
                        edits.push_back(
                            { parts[0].from, parts[0].to, anchored_at_root(ref.target.element) });
                    }
                }
            };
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
                        return insert_top_level(src, parsed,
                            Printer(parsed.model)
                                .relationship(o.relationship)); // re-indented there
                    },
                    [&](const op::RemoveRelationship& o) -> Plan {
                        auto r = map.relationships.find(o.id);
                        if (r == map.relationships.end()) {
                            return std::nullopt;
                        }
                        // The lines on it go too, and what hangs from it stays: printed again.
                        if (parsed.model.named_by(o.id)) {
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
                        if (!SourcePatcher(parsed, edits).renumber_routes_by_ends(nullptr, o.id)) {
                            return std::nullopt;
                        }
                        return merge_edits(std::move(edits));
                    },
                    [&](const op::ReconnectRelationship& o) -> Plan {
                        Edits edits;
                        if (!SourcePatcher(parsed, edits).reconnect(o)) {
                            return std::nullopt;
                        }
                        return merge_edits(std::move(edits));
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
                        Edits edits;
                        if (!SourcePatcher(parsed, edits).rename_relationships(o)) {
                            return std::nullopt;
                        }
                        return merge_edits(std::move(edits));
                    },
                    [&](const op::AddView& o) -> Plan {
                        auto trimmed = trim_end(src);
                        return Edits { { u32(trimmed.size()), u32(src.size()),
                            "\n\n" + Printer(parsed.model).view(o.view) + "\n" } };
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
                            Printer(parsed.model).view(o.view) } };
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
                        return insert_into_body(src, *map.model, Printer().scenario(o.scenario, 0));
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
                        // The steps of a frame nested too deep are only in the text.
                        if (parsed.tree.nested_too_deep) {
                            return std::nullopt;
                        }
                        // Printed flush left, then each further line at the declaration's own
                        // indent.
                        std::string indent = indent_of(src, s->second.decl.from);
                        auto lines = split_lines(Printer(parsed.model).scenario(o.scenario, 0));
                        for (std::size_t i = 1; i < lines.size(); ++i) {
                            if (!lines[i].empty()) {
                                lines[i] = indent + lines[i];
                            }
                        }
                        return Edits { { s->second.decl.from, s->second.decl.to,
                            join(lines, "\n") } };
                    },
                    [&](const op::SetLayout& o) -> Plan { return plan_set_layout(src, parsed, o); },
                    [&](const op::SetSelectors& o) -> Plan {
                        return plan_set_selectors(src, parsed, o);
                    },
                    [&](const op::SetViewOf& o) -> Plan {
                        return plan_set_view_of(src, parsed, o);
                    },
                    [&](const op::SetAutonumber& o) -> Plan {
                        return plan_set_autonumber(src, parsed, o);
                    },
                    [&](const op::AddHint& o) -> Plan {
                        auto v = map.views.find(o.view);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        const auto& vs = v->second;
                        std::string text = Printer(parsed.model).hint(o.hint, view_scope(o.view));
                        std::size_t index = o.index.value_or(vs.hints.size());
                        if (index >= vs.hints.size()) {
                            return insert_into_body(src, vs.body, text);
                        }
                        const Span& next = vs.hints[index];
                        std::size_t ls = line_start(src, next.from);
                        if (trim(src.substr(ls, next.from - ls)).empty()) {
                            return Edits { { u32(ls), u32(ls),
                                indent_of(src, next.from) + text + "\n" } };
                        }
                        // After the `{` on its line: a line holds one statement, so the hint
                        // that was there moves to a line of its own.
                        // At the indentation of the body's other statements, so that none of
                        // them goes on with it.
                        const std::string inset
                            = statement_indent(src, vs.body, vs.body.to - 1)
                                  .value_or(indent_of(src, next.from) + std::string(kBodyIndent));
                        return Edits { { next.from, next.from, text + "\n" + inset } };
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
                            replacement_hint(src, span, view->hints[o.index], o.hint, parsed.model,
                                view_scope(o.view), written) } };
                    },
                    [&](const op::AddDecoration& o) -> Plan {
                        auto v = map.views.find(o.view);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        const auto& vs = v->second;
                        std::string text = print_decoration(
                            o.decoration, view_names(o.view), view_decorations(o.view));
                        std::size_t index = o.index.value_or(vs.decorations.size());
                        Edits edits;
                        unhide_arrow_ends(o.view, o.decoration, std::nullopt, edits);
                        if (index >= vs.decorations.size()) {
                            append(edits, insert_into_body(src, vs.body, text));
                            return edits;
                        }
                        const Span& next = vs.decorations[index];
                        std::size_t ls = line_start(src, next.from);
                        if (!trim(src.substr(ls, next.from - ls)).empty()) {
                            return std::nullopt;
                        }
                        // Above the comment lines that describe the decoration it goes in front of.
                        const std::string indent = indent_of(src, next.from);
                        ls = comments_above(src, ls);
                        edits.push_back({ u32(ls), u32(ls), indent + text + "\n" });
                        return edits;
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
                        Edits edits;
                        if (before.name != after.name) {
                            unhide_arrow_ends(o.view, after, o.index, edits);
                        }
                        auto with = [&](TextEdit e) {
                            edits.push_back(std::move(e));
                            return std::move(edits);
                        };
                        const Span* look = nullptr;
                        for (const Span& l : v->second.decoration_looks) {
                            if (l.from >= span.from && l.to <= span.to) {
                                look = &l;
                            }
                        }
                        Decoration bare = after;
                        bare.style.reset();
                        const std::function<std::string(const std::string&)> name
                            = view_names(o.view);
                        const std::string bare_text
                            = print_decoration(bare, name, view_decorations(o.view));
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
                            const std::string prefix = print_decoration(
                                anchorless(before), name, view_decorations(o.view));
                            if (written.starts_with(prefix) && written.size() > prefix.size()
                                && written[prefix.size()] == ' ') {
                                head = print_decoration(
                                           anchorless(after), name, view_decorations(o.view))
                                    + std::string(written.substr(prefix.size()));
                            }
                        }
                        // With the same look, only the part before it is rewritten, so the look
                        // stays as written (its layout and its comments).
                        if (look && before.style == after.style) {
                            return with({ span.from, look->from, head + " " });
                        }
                        // The printer writes a decoration's head, then its look: the look is what
                        // follows the look-less print. (Were that ever not so, the decoration is
                        // printed whole.)
                        const std::string whole
                            = print_decoration(after, name, view_decorations(o.view));
                        if (!whole.starts_with(bare_text)) {
                            return with({ span.from, span.to, whole });
                        }
                        return with({ span.from, span.to, head + whole.substr(bare_text.size()) });
                    },
                    [&](const op::UseLibrary& o) -> Plan {
                        // After the last `import`, or at the top of the file.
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
                    [&](const op::DescribeModel& o) -> Plan {
                        return plan_describe_model(src, parsed, o);
                    },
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

        /// The first error of `after` that `before` does not have, or has fewer times.
        const Diagnostic* new_error(const ParseResult& before, const ParseResult& after)
        {
            std::map<std::string_view, std::size_t> known;
            for (const Diagnostic& d : before.diagnostics) {
                if (d.severity == Severity::Error) {
                    ++known[d.message];
                }
            }
            auto found = std::ranges::find_if(after.diagnostics, [&](const Diagnostic& d) {
                if (d.severity != Severity::Error) {
                    return false;
                }
                const auto had = known.find(d.message);
                if (had == known.end() || had->second == 0) {
                    return true;
                }
                --had->second;
                return false;
            });
            return found == after.diagnostics.end() ? nullptr : &*found;
        }

        /// The first line of `text` that `other` does not have in its place, or of `other` where
        /// `text` ends, without its blanks.
        std::string first_other_line(std::string_view text, std::string_view other)
        {
            const auto differs = std::ranges::mismatch(text, other).in1;
            const auto at = static_cast<std::size_t>(differs - text.begin());
            const std::string_view in = at < text.size() ? text : other;
            const std::size_t from = line_start(in, at);
            return std::string(trim(in.substr(from, line_end(in, at) - from)));
        }

        /// The end of a run of removals of hints or of decorations (`Removal`) from `i`, view by
        /// view, each at a lower index than the one before in its view, so each still names what it
        /// named in the first parse.
        template <class Removal>
        std::size_t falling_removals(
            const std::vector<Operation>& steps, std::size_t i, const Removal& first)
        {
            std::size_t end = i + 1;
            std::set<std::string_view> seen { first.view };
            const Removal* last = &first;
            for (; end < steps.size(); ++end) {
                const auto* next = std::get_if<Removal>(&steps[end]);
                if (!next) {
                    break;
                }
                const bool same_view = next->view == last->view;
                if (same_view ? next->index >= last->index : !seen.insert(next->view).second) {
                    break;
                }
                last = next;
            }
            return end;
        }

        /// Deletes `spans` (in any order). Each is a statement, a line of its own (a line holds one
        /// statement): each goes with its line, and `merge_edits` joins the deletions of
        /// neighbouring lines.
        Plan delete_spans(std::string_view src, std::vector<Span> spans)
        {
            std::sort(spans.begin(), spans.end(),
                [](const Span& a, const Span& b) { return a.from < b.from; });
            std::vector<TextEdit> edits;
            edits.reserve(spans.size());
            for (const Span& span : spans) {
                edits.push_back(deletion(src, span));
            }
            return merge_edits(std::move(edits));
        }

        /// The edits of a run of removals (falling_removals): `items` are the spans, in each view's
        /// source, of what they remove.
        template <class Removal>
        Plan plan_removals(std::string_view src, const ParseResult& parsed,
            const std::vector<Operation>& steps, std::size_t i, std::size_t end,
            std::vector<Span> ViewSource::* items)
        {
            std::vector<Span> spans;
            spans.reserve(end - i);
            for (std::size_t s = i; s < end; ++s) {
                const auto& removal = std::get<Removal>(steps[s]);
                auto v = parsed.source_map.views.find(removal.view);
                if (v == parsed.source_map.views.end()
                    || removal.index >= (v->second.*items).size()) {
                    return std::nullopt;
                }
                spans.push_back((v->second.*items)[removal.index]);
            }
            return delete_spans(src, std::move(spans));
        }

        /// Where the run of steps from `i` that can be planned against one parse ends (a group move
        /// or a delete makes such runs): rewrites of different hints (every hint keeps its place),
        /// removals of hints, or of decorations, in falling order in each view (each index still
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
        /// order in each view, or all appends without an index.
        Plan plan_run(std::string_view src, const ParseResult& parsed,
            const std::vector<Operation>& steps, std::size_t i, std::size_t end)
        {
            if (end == i + 1) {
                return plan(src, parsed, steps[i]);
            }
            if (std::holds_alternative<op::RemoveHint>(steps[i])) {
                return plan_removals<op::RemoveHint>(
                    src, parsed, steps, i, end, &ViewSource::hints);
            }
            if (std::holds_alternative<op::RemoveDecoration>(steps[i])) {
                return plan_removals<op::RemoveDecoration>(
                    src, parsed, steps, i, end, &ViewSource::decorations);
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
                Printer printer(parsed.model);
                if (by_ends) {
                    printer.count_lines();
                }
                for (std::size_t s = i; s < end; ++s) {
                    lines.push_back(printer.hint(std::get<op::AddHint>(steps[s]).hint,
                        scope_of_view(parsed.model, add->view)));
                }
                return insert_into_body(src, v->second.body, join(lines, "\n"));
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

        bool is_continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

    } // namespace

} // namespace patching

std::string apply_edits(std::string_view source, std::vector<TextEdit> edits)
{
    // In one pass, so that many edits cost no more than the text they are in.
    std::string out;
    out.reserve(source.size());
    std::size_t at = 0;
    // Of two at one place, the one listed last is written first.
    std::stable_sort(edits.begin(), edits.end(),
        [](const TextEdit& a, const TextEdit& b) { return b.from < a.from; });
    for (const auto& e : std::views::reverse(edits)) {
        if (at < e.from) {
            out += source.substr(at, e.from - at);
        }
        out += e.insert;
        at = std::max<std::size_t>(at, e.to);
    }
    out += source.substr(std::min(at, source.size()));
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

namespace {

    /// Why `op` cannot be written in this text: it changes something an import brought, which is
    /// written in another file. Nothing when it changes only what this text declares.
    std::optional<std::string> imported_change(
        const Model& model, const Operation& op, std::string_view file)
    {
        auto refuse = [&](std::string_view what, std::string_view name, const std::string& from) {
            return open_imported_file(
                std::string(what) + " \"" + std::string(name) + "\" is declared", file, from);
        };
        auto element = [&](const std::optional<ElementId>& id) -> std::optional<std::string> {
            if (!id) {
                return std::nullopt;
            }
            const Element* e = model.elements.find(*id);
            if (!e || !e->imported_from) {
                return std::nullopt;
            }
            return refuse("Element", *id, *e->imported_from);
        };
        auto line = [&](const RelationshipId& id) -> std::optional<std::string> {
            const Relationship* r = model.relationships.find(id);
            if (!r || !r->imported_from) {
                return std::nullopt;
            }
            return refuse("Line", r->label.value_or(id), *r->imported_from);
        };
        auto rule = [&](std::size_t index) -> std::optional<std::string> {
            if (index >= model.styles.size() || !model.styles[index].imported_from) {
                return std::nullopt;
            }
            return open_imported_file(
                "This style block is written", file, *model.styles[index].imported_from);
        };
        auto theme = [&](std::string_view name) -> std::optional<std::string> {
            auto t = std::ranges::find(model.themes, name, &ThemeDef::name);
            if (t == model.themes.end() || !t->imported_from) {
                return std::nullopt;
            }
            return refuse("Theme", name, *t->imported_from);
        };
        // Putting something into an imported group changes what that file's group holds.
        auto group = [&](const std::optional<GroupId>& id) -> std::optional<std::string> {
            const Group* g = id ? model.groups.find(*id) : nullptr;
            if (!g || !g->imported_from) {
                return std::nullopt;
            }
            return refuse("Group", g->name, *g->imported_from);
        };
        auto scenario = [&](const ElementId& id) -> std::optional<std::string> {
            const Scenario* sc = model.scenarios.find(id);
            if (!sc || !sc->imported_from) {
                return std::nullopt;
            }
            return refuse("Scenario", id, *sc->imported_from);
        };
        return std::visit(
            [&](const auto& o) -> std::optional<std::string> {
                using T = std::decay_t<decltype(o)>;
                if constexpr (std::is_same_v<T, op::Batch>) {
                    for (const auto& step : o.operations) {
                        if (auto why = imported_change(model, step, file)) {
                            return why;
                        }
                    }
                    return std::nullopt;
                } else if constexpr (std::is_same_v<T, op::AddElement>) {
                    if (auto why = element(o.element.parent)) {
                        return why;
                    }
                    return group(o.element.group);
                } else if constexpr (std::is_same_v<T, op::AddGroup>) {
                    return group(o.group.parent);
                } else if constexpr (std::is_same_v<T, op::RemoveElement>
                    || std::is_same_v<T, op::RenameElement>
                    || std::is_same_v<T, op::ChangeElementId>) {
                    return element(o.id);
                } else if constexpr (std::is_same_v<T, op::MoveElement>) {
                    if (auto why = element(o.id)) {
                        return why;
                    }
                    if (auto why = element(o.parent)) {
                        return why;
                    }
                    return group(o.group);
                } else if constexpr (std::is_same_v<T, op::UpdateElement>) {
                    return element(o.element.id);
                } else if constexpr (std::is_same_v<T, op::RemoveRelationship>
                    || std::is_same_v<T, op::ReconnectRelationship>
                    || std::is_same_v<T, op::SetRelationshipLabel>) {
                    return line(o.id);
                } else if constexpr (std::is_same_v<T, op::UpdateRelationship>) {
                    return line(o.relationship.id);
                } else if constexpr (std::is_same_v<T, op::RenameRelationships>) {
                    for (const auto& r : o.renames) {
                        if (auto why = line(r.from)) {
                            return why;
                        }
                    }
                    return std::nullopt;
                } else if constexpr (std::is_same_v<T, op::RemoveGroup>) {
                    return group(o.id);
                } else if constexpr (std::is_same_v<T, op::UnuseLibrary>) {
                    if (!model.libraries) {
                        return std::nullopt;
                    }
                    auto u = std::ranges::find(*model.libraries, o.alias, &LibraryUse::alias);
                    if (u == model.libraries->end() || !u->imported_from) {
                        return std::nullopt;
                    }
                    return refuse("Library", o.alias, *u->imported_from);
                } else if constexpr (std::is_same_v<T, op::RemoveStyleRule>
                    || std::is_same_v<T, op::UpdateStyleRule>) {
                    return rule(o.index);
                } else if constexpr (std::is_same_v<T, op::RemoveTheme>) {
                    return theme(o.name);
                } else if constexpr (std::is_same_v<T, op::UpdateTheme>) {
                    return theme(o.theme.name);
                } else if constexpr (std::is_same_v<T, op::RemoveScenario>) {
                    return scenario(o.id);
                } else if constexpr (std::is_same_v<T, op::ReplaceScenario>) {
                    return scenario(o.scenario.id);
                } else {
                    return std::nullopt;
                }
            },
            op);
    }

} // namespace

Result<SourceUpdate> update_source(std::string_view source, const Operation& op,
    const ParseResult* parsed_in, const ParseOptions& given)
{
    // Without options of its own, the edit is parsed as the text it patches was.
    const ParseOptions& options
        = given.libraries || given.imports || !parsed_in ? given : parsed_in->options;
    ParseResult own;
    if (!parsed_in) {
        own = parse(source, options);
    }
    const ParseResult& parsed = parsed_in ? *parsed_in : own;
    if (auto why = imported_change(parsed.model, op, options.file)) {
        return Error { std::move(*why) };
    }

    auto applied = apply_operation(parsed.model, op);
    if (!applied) {
        return applied.error();
    }
    Model expected = std::move(applied->model);
    // A route or a connector that names a line among others between the same ends names it by its
    // name: the lines take one, in the model and, after the steps, in the text.
    op::RenameRelationships names = LineNamer(expected).name_routed_lines();
    if (!names.renames.empty() && !apply_in_place(expected, names, Inverse::Discarded)) {
        names.renames.clear();
    }
    std::vector<Operation> steps;
    if (const auto* batch = std::get_if<op::Batch>(&op)) {
        // A removal in a batch is written in steps too, worked out against the model as it is
        // there, after the steps before it. One scan first: when the model has no line on a line
        // and nothing on one (most), and no step puts one there, no step has steps, and no model is
        // kept.
        if (!parsed.model.named_by([](std::string_view) { return true; })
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
        std::vector<TextEdit> naming;
        if (!patching::SourcePatcher(stepped, naming).name_lines_by_ends(names, routed, own_refs)) {
            minimal = false;
        } else if (!naming.empty()) {
            current = apply_edits(current, patching::merge_edits(std::move(naming)));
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
        if (patching::error_count(final_parse) > patching::error_count(parsed)) {
            minimal = false;
        } else if (const std::string wanted = print(expected); print(final_parse.model) != wanted
            || !patching::same_attachments(final_parse.model, expected)
            || patching::other_memberships(final_parse.model, expected)) {
            const auto* of = std::get_if<op::SetViewOf>(&op);
            const auto view
                = of ? parsed.source_map.views.find(of->view) : parsed.source_map.views.end();
            if (view != parsed.source_map.views.end()
                && patching::only_adds_to_view(
                    final_parse.model, expected, wanted, of->view, view->second)) {
                expected = final_parse.model;
            } else {
                minimal = false;
            }
        }
    }
    if (!minimal) {
        if (parsed.tree.nested_too_deep) {
            // The model does not hold what is in that block, so printing it would delete the text.
            return Error { "The text could not keep this edit: a block in it is nested more than "
                + std::to_string(kMaxNesting) + " levels deep; move that block in the text first" };
        }
        current = print(expected);
        current_parse = parse(current, options);
        if (current_parse->tree.nested_too_deep) {
            return Error { "The text could not keep this edit: blocks can be nested at most "
                + std::to_string(kMaxNesting) + " levels deep" };
        }
        // An edit can make a group's name read as another element where a member writes it (a
        // rename or an added element that hides it): the text could not say the model, so it is
        // refused.
        if (auto why = patching::other_memberships(current_parse->model, expected)) {
            return Error { "The text could not keep this edit: " + *why };
        }
        if (auto why = patching::other_attachments(current_parse->model, expected)) {
            return Error { "The text could not keep this edit: " + *why };
        }
        // A name the printer has no other spelling for can be hidden by the edit too, as a line's
        // name is by an element nearer to its view.
        if (const std::string back = print(current_parse->model); back != current) {
            auto why = patching::hidden_line(source, parsed, expected);
            if (const Diagnostic* error
                = why ? nullptr : patching::new_error(parsed, *current_parse)) {
                why = error->message;
            }
            return Error { "The text could not keep this edit: "
                + (why ? *why
                       : "\"" + patching::first_other_line(current, back)
                            + "\" would not read the same") };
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
