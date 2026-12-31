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
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/overloaded.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/render/svg.hpp"

#include "error_lines.hpp"
#include "lowering.hpp"
#include "patching.hpp"

namespace dd::dsl {

namespace patching {

    /// Where the line that `pos` is on starts.
    std::size_t line_start(std::string_view src, std::size_t pos)
    {
        if (pos == 0) {
            return 0;
        }
        const auto i = src.rfind('\n', pos - 1);
        return i == std::string_view::npos ? 0 : i + 1;
    }

    /// Where the line that `pos` is on ends, before its line break.
    std::size_t line_end(std::string_view src, std::size_t pos)
    {
        auto i = src.find('\n', pos);
        return i == std::string_view::npos ? src.size() : i;
    }

    /// The spaces and tabs at the start of the line that `pos` is on.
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

    namespace {

        /// Whether the `}` of a body on several lines has nothing before it on its line.
        bool closes_on_its_own_line(std::string_view src, Span body)
        {
            const std::size_t close = body.to - 1;
            const std::size_t ls = line_start(src, close);
            return ls > body.from && trim(src.substr(ls, close - ls)).empty();
        }

        /// What is between the braces of a body, without the blanks next to them.
        std::string_view inside_of(std::string_view src, Span body)
        {
            return trim(src.substr(body.from + 1, body.to - body.from - 2));
        }

    } // namespace

    std::string inset_of(std::string_view src, Span body)
    {
        const std::size_t close = body.to - 1;
        // At the indentation of the body's least indented statement, so that the new one does not
        // read as a line of the statement above it (the line rules).
        if (closes_on_its_own_line(src, body)) {
            return statement_indent(src, body, line_start(src, close))
                .value_or(indent_of(src, close) + std::string(kBodyIndent));
        }
        const bool spans_lines = inside_of(src, body).find('\n') != std::string_view::npos;
        return (spans_lines ? statement_indent(src, body, close) : std::nullopt)
            .value_or(indent_of(src, body.from) + std::string(kBodyIndent));
    }

    std::vector<TextEdit> insert_lines(std::string_view src, Span body, const std::string& lines)
    {
        const std::size_t close = body.to - 1;
        if (closes_on_its_own_line(src, body)) {
            const std::size_t ls = line_start(src, close);
            return { { u32(ls), u32(ls), lines } };
        }
        const std::string last = indent_of(src, body.from); // the `}` gets a line of its own
        const std::string_view inner = inside_of(src, body);
        if (inner.empty()) {
            return { { body.from, body.to, "{\n" + lines + last + "}" } };
        }
        // Before the `}`, over the blanks there; the body's own text stays where it is, so an
        // edit inside it (a reference the insertion hides) does not overlap this one.
        std::size_t keep = close;
        while (keep > body.from + 1 && (src[keep - 1] == ' ' || src[keep - 1] == '\t')) {
            --keep;
        }
        const TextEdit end { u32(keep), u32(close), "\n" + lines + last };
        // A body over several lines whose `}` ends its last statement's line keeps its text.
        if (inner.find('\n') != std::string_view::npos) {
            return { end };
        }
        // Turn a one-line body into a multi-line one, a line holds one statement: its statement
        // moves to a line of its own after the `{`, and the new one goes after it.
        const auto first = u32(inner.data() - src.data());
        return { { body.from + 1, first, "\n" + inset_of(src, body) }, end };
    }

    std::vector<TextEdit> insert_into_body(
        std::string_view src, Span body, const std::string& statement, Entries entries)
    {
        const bool holds_some = !inside_of(src, body).empty();
        if (closes_on_its_own_line(src, body) || statement.find('\n') != std::string::npos
            || (holds_some && entries == Entries::OnePerLine)) {
            const std::string indent = inset_of(src, body);
            auto lines = split_lines(statement);
            for (auto& l : lines) {
                if (!l.empty()) {
                    l = indent + l;
                }
            }
            return insert_lines(src, body, join(lines, "\n") + "\n");
        }
        const std::size_t close = body.to - 1;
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

    bool is_left_open(const Node& block)
    {
        const Node* body = block.child(NodeType::ViewBody);
        body = body ? body : block.child(NodeType::ThemeBody);
        body = body ? body : block.child(NodeType::KindBody);
        return body && !body->children.empty() && body->children.front().type == NodeType::Punct
            && body->children.back().type != NodeType::Punct;
    }

    namespace {

        /// The first view of `scenario` that lacks its `}`; nothing when there is none.
        std::optional<Span> open_view_of(const ParseResult& parsed, const std::string& scenario)
        {
            const std::vector<Node>& blocks = parsed.tree.root.children;
            for (const auto& v : parsed.model.views) {
                const auto written = parsed.source_map.views.find(v.id);
                if (v.scenario != scenario || written == parsed.source_map.views.end()) {
                    continue;
                }
                const Span& decl = written->second.decl;
                const auto block = std::ranges::lower_bound(blocks, decl.from, { }, &Node::from);
                if (block == blocks.end() || block->from != decl.from || is_left_open(*block)) {
                    return decl;
                }
            }
            return std::nullopt;
        }

    } // namespace

    std::vector<TextEdit> cut_statements(std::string_view src, const std::vector<Span>& decls)
    {
        const auto whole_lines = [&](const TextEdit& e) {
            return e.from != e.to && (e.from == 0 || src[e.from - 1] == '\n')
                && (e.to == src.size() || src[e.to - 1] == '\n');
        };
        std::vector<TextEdit> each;
        each.reserve(decls.size());
        for (const Span& decl : decls) {
            each.push_back(deletion(src, decl));
        }
        std::vector<TextEdit> out;
        for (TextEdit& e : merge_edits(std::move(each))) {
            if (!out.empty() && whole_lines(out.back()) && whole_lines(e)
                && trim(src.substr(out.back().to, e.from - out.back().to)).empty()) {
                out.back().to = e.to;
            } else {
                out.push_back(std::move(e));
            }
        }
        for (TextEdit& e : out) {
            if (whole_lines(e)) {
                e = cut(src, Lines { .from = e.from, .to = e.to });
            }
        }
        return merge_edits(std::move(out));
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

        /// The edits that write `operation`, one case for each type, or nothing when only printing
        /// the document again can. The caller parses the result and checks it.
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
                        return plan_remove_elements(src, parsed, { o.id });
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
                        return cut_statements(src, { v->second.decl });
                    },
                    [&](const op::RenameView& o) -> Plan {
                        auto v = map.views.find(o.id);
                        if (v == map.views.end()) {
                            return std::nullopt;
                        }
                        return Edits { { v->second.name.from, v->second.name.to, o.to } };
                    },
                    [&](const op::MoveView& o) -> Plan { return plan_move_view(src, parsed, o); },
                    [&](const op::ReplaceView& o) -> Plan {
                        auto v = map.views.find(o.view.id);
                        if (v == map.views.end() || error_in(src, parsed, v->second.decl)) {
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
                        // One with an error can hold lines the model does not: when its `}` is
                        // missing, those of the statements after it. So can a view without its `}`.
                        if (s == map.scenarios.end() || error_in(src, parsed, s->second.decl)
                            || open_view_of(parsed, o.id)) {
                            return std::nullopt;
                        }
                        std::vector<Span> gone { s->second.decl };
                        for (const auto& v : parsed.model.views) {
                            if (v.scenario && *v.scenario == o.id) {
                                auto vs = map.views.find(v.id);
                                if (vs == map.views.end()) {
                                    return std::nullopt;
                                }
                                gone.push_back(vs->second.decl);
                            }
                        }
                        return cut_statements(src, gone);
                    },
                    [&](const op::ReplaceScenario& o) -> Plan {
                        return plan_replace_scenario(src, parsed, o.scenario);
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
                        auto edits = plan_replace_decoration(src, parsed, o);
                        const View* view = parsed.model.views.find(o.view);
                        if (edits && view && view->decorations[o.index].name != o.decoration.name) {
                            unhide_arrow_ends(o.view, o.decoration, o.index, *edits);
                        }
                        return edits;
                    },
                    [&](const op::UseLibrary& o) -> Plan {
                        return plan_use_library(src, parsed, o);
                    },
                    [&](const op::UnuseLibrary& o) -> Plan {
                        return plan_unuse_library(src, parsed, o.alias);
                    },
                    [&](const op::RenameLibrary& o) -> Plan {
                        return plan_rename_library(src, parsed, o);
                    },
                    [&](const op::SetLibraryRange& o) -> Plan {
                        return plan_set_library_range(src, parsed, o);
                    },
                    // update_source writes these on their own (update_import).
                    [&](const op::AddImport&) -> Plan { return std::nullopt; },
                    [&](const op::RemoveImport&) -> Plan { return std::nullopt; },
                    [&](const op::AddStyleRule& o) -> Plan {
                        return plan_add_style(src, parsed, o.rule, o.index);
                    },
                    [&](const op::RemoveStyleRule& o) -> Plan {
                        if (map.styles.size() != parsed.model.styles.size()
                            || o.index >= map.styles.size()) {
                            return std::nullopt;
                        }
                        return cut_statements(src, { map.styles[o.index].decl });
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
                        return plan_remove_theme(src, parsed, o.name);
                    },
                    [&](const op::RenameTheme& o) -> Plan {
                        return plan_rename_theme(src, parsed, o);
                    },
                    [&](const op::UpdateTheme& o) -> Plan {
                        return plan_update_theme(src, parsed, o.theme);
                    },
                    [&](const op::AddKind& o) -> Plan {
                        return plan_add_kind(src, parsed, o.kind, o.index);
                    },
                    [&](const op::RemoveKind& o) -> Plan {
                        return plan_remove_kind(src, parsed, o.name);
                    },
                    [&](const op::RenameKind& o) -> Plan {
                        return plan_rename_kind(src, parsed, o);
                    },
                    [&](const op::UpdateKind& o) -> Plan {
                        return plan_update_kind(src, parsed, o.kind);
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
                    [&](const op::GroupElements& o) -> Plan {
                        return plan_group_elements(src, parsed, o);
                    },
                    [&](const op::Ungroup& o) -> Plan { return plan_ungroup(src, parsed, o); },
                    [&](const op::RenameGroup& o) -> Plan { return plan_rename_group(parsed, o); },
                    [&](const op::Batch&) -> Plan { return std::nullopt; },
                },
                static_cast<const Operation::variant&>(operation));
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
        /// names what it named before the run), removals of elements, and hints appended to one
        /// view. Any other step is a run of its own.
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
            } else if (std::holds_alternative<op::RemoveElement>(steps[i])) {
                while (
                    end < steps.size() && std::holds_alternative<op::RemoveElement>(steps[end])) {
                    ++end;
                }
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

        /// Whether `op` says what it is about by a name the text gives, not by an index among the
        /// view's hints or decorations or by a line's id (`a->b#2`), which move when a statement
        /// that had an error is read before them.
        bool by_name(const Operation& op)
        {
            if (const auto* hint = std::get_if<op::AddHint>(&op)) {
                return !hint->index;
            }
            return std::holds_alternative<op::AddElement>(op)
                || std::holds_alternative<op::RemoveElement>(op)
                || std::holds_alternative<op::AddRelationship>(op)
                || std::holds_alternative<op::SetSelectors>(op);
        }

        /// Whether `op` rewrites lines that it is not about, which name what it is about: those
        /// keep their errors, while an edit can replace what is wrong on its own lines.
        ErrorLines::Rewrites rewrites(const Operation& op)
        {
            return std::visit(
                [](const auto& o) {
                    using T = std::decay_t<decltype(o)>;
                    constexpr bool removes = std::is_same_v<T, op::RemoveElement>
                        || std::is_same_v<T, op::RemoveRelationship>
                        || std::is_same_v<T, op::RemoveGroup> || std::is_same_v<T, op::RemoveView>
                        || std::is_same_v<T, op::RemoveScenario>
                        || std::is_same_v<T, op::RemoveHint>
                        || std::is_same_v<T, op::RemoveDecoration>
                        || std::is_same_v<T, op::RemoveStyleRule>
                        || std::is_same_v<T, op::RemoveTheme> || std::is_same_v<T, op::RemoveKind>
                        || std::is_same_v<T, op::UnuseLibrary>;
                    return removes || std::is_same_v<T, op::SetSelectors>
                            || std::is_same_v<T, op::MoveElement> || std::is_same_v<T, op::MoveView>
                            || std::is_same_v<T, op::ChangeElementId>
                            || std::is_same_v<T, op::RenameTheme>
                            || std::is_same_v<T, op::RenameKind>
                            || std::is_same_v<T, op::RenameLibrary>
                            || std::is_same_v<T, op::GroupElements>
                            || std::is_same_v<T, op::Ungroup>
                        ? ErrorLines::Rewrites::OtherLines
                        : ErrorLines::Rewrites::TheLinesItIsAbout;
                },
                static_cast<const Operation::variant&>(op));
        }

        /// Why an edit is refused whose text has `error`, which it had not before.
        Error would_add(const Diagnostic& error)
        {
            return Error { "The text could not keep this edit, which would add an error to it: "
                + error.message };
        }

        /// The first error of the text, which has one, or of `span` when one is there.
        const Diagnostic& error_near(
            std::string_view src, const ParseResult& parsed, std::optional<Span> span)
        {
            const Diagnostic* there = span ? error_in(src, parsed, *span) : nullptr;
            return there ? *there : *errors_of(src, parsed).front().error;
        }

        /// The block that `op` writes anew or takes out whole, which it cannot when the block has
        /// an error.
        std::optional<Span> written_anew(
            std::string_view src, const ParseResult& parsed, const Operation& op)
        {
            const SourceMap& map = parsed.source_map;
            if (const auto* o = std::get_if<op::ReplaceView>(&op)) {
                const auto v = map.views.find(o->view.id);
                return v == map.views.end() ? std::nullopt : std::optional(v->second.decl);
            }
            if (const auto* o = std::get_if<op::ReplaceScenario>(&op)) {
                const auto s = map.scenarios.find(o->scenario.id);
                return s == map.scenarios.end() ? std::nullopt : std::optional(s->second.decl);
            }
            if (const auto* o = std::get_if<op::RemoveScenario>(&op)) {
                const auto s = map.scenarios.find(o->id);
                if (s == map.scenarios.end()) {
                    return std::nullopt;
                }
                return error_in(src, parsed, s->second.decl) ? s->second.decl
                                                             : open_view_of(parsed, o->id);
            }
            if (const auto* o = std::get_if<op::RemoveTheme>(&op)) {
                const auto t = theme_index(parsed, o->name);
                return t ? std::optional(map.themes[*t].decl) : std::nullopt;
            }
            if (const auto* o = std::get_if<op::RemoveKind>(&op)) {
                const auto k = kind_index(parsed, o->name);
                return k ? std::optional(map.kinds[*k].decl) : std::nullopt;
            }
            return std::nullopt;
        }

        /// The edits of steps [i, end), a run `run_end` found, planned against one parse. A run of
        /// more than one step is all rewrites, all removals (of hints or of decorations) in falling
        /// order in each view, all removals of elements, or all appends without an index.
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
            if (std::holds_alternative<op::RemoveElement>(steps[i])) {
                std::vector<ElementId> picked;
                picked.reserve(end - i);
                for (std::size_t s = i; s < end; ++s) {
                    picked.push_back(std::get<op::RemoveElement>(steps[s]).id);
                }
                return plan_remove_elements(src, parsed, picked);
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
        std::vector<Span> shifted(const std::vector<Span>& spans, std::vector<TextEdit> edits)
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

        /// Whether `c` is a byte of a UTF-8 character after its first.
        bool is_continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

    } // namespace

} // namespace patching

std::string apply_edits(std::string_view source, const std::vector<TextEdit>& edits)
{
    // In one pass, so that many edits cost no more than the text they are in.
    std::string out;
    out.reserve(source.size());
    std::size_t at = 0;
    for (const TextEdit* e : patching::as_written(edits)) {
        if (at < e->from) {
            out += source.substr(at, e->from - at);
        }
        out += e->insert;
        at = std::max<std::size_t>(at, e->to);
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

    /// The number of the line that `at` is on.
    std::string line_number(std::string_view source, std::size_t at)
    {
        return std::to_string(1 + std::ranges::count(source.substr(0, at), '\n'));
    }

    /// Why `op` cannot rename a theme, a kind or a library: the text names one by the new name
    /// already, which nothing declares, so what names it would be drawn another way or show
    /// something else.
    std::optional<std::string> name_in_use(
        std::string_view source, const ParseResult& parsed, const Operation& op)
    {
        if (const auto* batch = std::get_if<op::Batch>(&op)) {
            for (const Operation& step : batch->operations) {
                if (auto why = name_in_use(source, parsed, step)) {
                    return why;
                }
            }
            return std::nullopt;
        }
        // One that is declared, or built in, is refused as such, unless a step before frees it.
        std::optional<std::size_t> at;
        std::string_view what = "theme";
        std::string to;
        if (const auto* theme = std::get_if<op::RenameTheme>(&op)) {
            to = theme->to;
            if (!find_theme(to) && !patching::theme_index(parsed, to)) {
                at = patching::theme_named_at(source, parsed, to);
            }
        } else if (const auto* kind = std::get_if<op::RenameKind>(&op)) {
            to = kind->to;
            what = "kind";
            if (!find_kind(parsed.model.kinds, to)) {
                at = patching::kind_named_at(source, parsed, to);
            }
        } else if (const auto* library = std::get_if<op::RenameLibrary>(&op)) {
            to = library->to;
            const bool imported = parsed.model.libraries
                && std::ranges::find(*parsed.model.libraries, to, &LibraryUse::alias)
                    != parsed.model.libraries->end();
            const auto named = imported ? std::nullopt // in an imported file
                                        : patching::library_named_at(source, parsed, to);
            if (named && library->alias != to) {
                return "Line " + line_number(source, named->from)
                    + " names something of a library \"" + to
                    + "\" already, which is not imported: give this one another alias";
            }
        }
        if (!at) {
            return std::nullopt;
        }
        return "Line " + line_number(source, *at) + " names a " + std::string(what) + " \"" + to
            + "\" already, which is not declared: give this one another name";
    }

    /// Whether `op` holds one of these operations, in a batch too.
    template <class... Ops> bool holds(const Operation& op)
    {
        if (const auto* batch = std::get_if<op::Batch>(&op)) {
            return std::ranges::any_of(batch->operations, holds<Ops...>);
        }
        return (std::holds_alternative<Ops>(op) || ...);
    }

    /// Why a library cannot be imported as `op` says: its name or its range is none.
    std::optional<std::string> library_problem(const Operation& op)
    {
        if (const auto* batch = std::get_if<op::Batch>(&op)) {
            for (const Operation& step : batch->operations) {
                if (auto why = library_problem(step)) {
                    return why;
                }
            }
            return std::nullopt;
        }
        const std::string* range = nullptr;
        if (const auto* use = std::get_if<op::UseLibrary>(&op)) {
            if (names_file(use->use.name) || !library::is_library_name(use->use.name)) {
                return quote(use->use.name) + " is not a library's name";
            }
            range = &use->use.range;
        } else if (const auto* set = std::get_if<op::SetLibraryRange>(&op)) {
            range = &set->range;
        }
        if (range && *range != "*" && !library::is_valid_range(*range)) {
            return quote(*range) + " is not a version range, such as ^1.2";
        }
        return std::nullopt;
    }

    /// Calls `f` with the alias of each library that `op`, or a step of it, stops importing.
    template <class F> void each_unused_library(const Operation& op, const F& f)
    {
        if (const auto* batch = std::get_if<op::Batch>(&op)) {
            for (const Operation& step : batch->operations) {
                each_unused_library(step, f);
            }
        } else if (const auto* unuse = std::get_if<op::UnuseLibrary>(&op)) {
            f(unuse->alias);
        }
    }

    /// Whether what is named under `alias` lost its library between two models: none has the alias
    /// now, or another library does.
    bool library_lost(const Model& before, const Model& after, std::string_view alias)
    {
        const auto named = [&](const Model& model) -> const LibraryUse* {
            if (!model.libraries) {
                return nullptr;
            }
            const auto it = std::ranges::find(*model.libraries, alias, &LibraryUse::alias);
            return it == model.libraries->end() ? nullptr : &*it;
        };
        const LibraryUse* was = named(before);
        const LibraryUse* now = named(after);
        return !now || (was && was->name != now->name);
    }

    /// What the text writes at `at`, a library's name (`uml:class`), without its quotes.
    std::string library_item(std::string_view source, Span at)
    {
        const std::string_view written = source.substr(at.from, at.to - at.from);
        return written.starts_with('"') ? unquote(written) : std::string(written);
    }

    /// Why the libraries that `op` stopped importing have to stay: the text it left still names
    /// something of one, which no imported file imports either. A new alias needs no check: each
    /// name follows it.
    std::optional<std::string> library_needed(std::string_view source, const ParseResult& before,
        const Operation& op, std::string_view written, const ParseResult& after)
    {
        const auto named = patching::libraries_named(written, after);
        std::optional<std::string> why;
        each_unused_library(op, [&](const std::string& alias) {
            const auto still = named.find(alias);
            if (why || still == named.end() || !library_lost(before.model, after.model, alias)) {
                return;
            }
            // Its line in the text the person sees, unless other steps changed that text.
            std::string_view text = written;
            Span at = still->second;
            if (std::holds_alternative<op::UnuseLibrary>(op)) {
                if (const auto was = patching::library_named_at(source, before, alias)) {
                    text = source;
                    at = *was;
                }
            }
            why = "Line " + line_number(text, at.from) + " needs this library for "
                + library_item(text, at) + ": change what names it first";
        });
        return why;
    }

    /// Why the file at `path` has to stay imported in `source`: the text names something of a
    /// library that only this file imports. Not each such name has a diagnostic without it.
    std::optional<std::string> file_needed(std::string_view source, const ParseResult& before,
        const std::string& path, const ParseResult& after)
    {
        const auto& uses = before.model.libraries;
        std::optional<Span> first;
        for (const auto& [alias, at] : patching::libraries_named(source, before)) {
            if (uses && std::ranges::find(*uses, alias, &LibraryUse::alias) != uses->end()
                && library_lost(before.model, after.model, alias)
                && (!first || at.from < first->from)) {
                first = at;
            }
        }
        if (!first) {
            return std::nullopt;
        }
        return "Line " + line_number(source, first->from) + " needs " + quote(path) + " for "
            + library_item(source, *first) + ": change what names it first";
    }

    /// The update of an AddImport or a RemoveImport. The model it gives is the one read from the
    /// new text, since only reading the text says what the files bring.
    Result<SourceUpdate> update_import(std::string_view source, const ParseResult& parsed,
        const Operation& op, const ParseOptions& options)
    {
        const auto* gone = std::get_if<op::RemoveImport>(&op);
        auto edits = patching::plan_import(source, parsed, op, options.file);
        if (!edits) {
            return edits.error();
        }
        SourceUpdate out;
        out.edits = std::move(*edits);
        out.source = apply_edits(source, out.edits);
        out.result = parse(out.source, options);
        // What the text says about something that a removed file brought is a warning at times (a
        // kind, a theme), and it would be drawn another way.
        if (const Diagnostic* problem = patching::added_problem(
                parsed, out.result, out.edits, gone ? Severity::Warning : Severity::Error)) {
            // The edit adds or takes out whole lines, so what follows them was at another line.
            const TextEdit& edit = out.edits.front();
            const auto lines = [](std::string_view text) { return std::ranges::count(text, '\n'); };
            const auto below
                = problem->span.from >= edit.from ? lines(source) - lines(out.source) : 0;
            const std::string line = "Line " + std::to_string(problem->line + below);
            if (gone) {
                return Error { line + " needs " + quote(gone->path) + ": " + problem->message };
            }
            const bool in_import = problem->span.from >= edit.from
                && problem->span.from < edit.from + edit.insert.size();
            return Error { in_import ? problem->message : line + ": " + problem->message };
        }
        if (gone) {
            if (auto why = file_needed(source, parsed, gone->path, out.result)) {
                return Error { std::move(*why) };
            }
        }
        out.model = out.result.model;
        out.minimal = true;
        return out;
    }

    /// Whether `op` declares a kind, or changes one.
    bool declares_a_kind(const Operation& op) { return holds<op::AddKind, op::UpdateKind>(op); }

    /// line_kind_problem with the kinds of the built-in libraries that the document uses, which the
    /// model does not know.
    std::optional<std::string> library_kind_problem(const Model& before, const Model& after)
    {
        return line_kind_problem(
            after, before.kinds, after.kinds, [&](const std::string& kind) -> std::optional<bool> {
                const std::string library = lowering::builtin_library_of(after, kind);
                if (library.empty()) {
                    return std::nullopt;
                }
                const std::string_view id = std::string_view(kind).substr(kind.find(':') + 1);
                const bool line = library::builtin_relationship_kind_ids(library).contains(id);
                const bool element = library::builtin_kind_ids(library).contains(id)
                    || library::builtin_shape_ids(library).contains(id);
                return line == element ? std::nullopt : std::optional(line);
            });
    }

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
        auto kind = [&](std::string_view name) -> std::optional<std::string> {
            const KindDef* k = find_kind(model.kinds, name);
            if (!k || !k->imported_from) {
                return std::nullopt;
            }
            return refuse("Kind", name, *k->imported_from);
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
                } else if constexpr (std::is_same_v<T, op::GroupElements>) {
                    for (const ElementId& id : o.elements) {
                        if (auto why = element(id)) {
                            return why;
                        }
                    }
                    for (const GroupId& id : o.nested) {
                        if (auto why = group(id)) {
                            return why;
                        }
                    }
                    return std::nullopt;
                } else if constexpr (std::is_same_v<T, op::Ungroup>) {
                    for (const GroupId& id : o.ids) {
                        if (auto why = group(id)) {
                            return why;
                        }
                    }
                    return std::nullopt;
                } else if constexpr (std::is_same_v<T, op::RemoveGroup>
                    || std::is_same_v<T, op::RenameGroup>) {
                    return group(o.id);
                } else if constexpr (std::is_same_v<T, op::UnuseLibrary>
                    || std::is_same_v<T, op::RenameLibrary>
                    || std::is_same_v<T, op::SetLibraryRange>) {
                    if (!model.libraries) {
                        return std::nullopt;
                    }
                    auto u = std::ranges::find(*model.libraries, o.alias, &LibraryUse::alias);
                    if (u == model.libraries->end() || !u->imported_from) {
                        return std::nullopt;
                    }
                    return open_imported_file(
                        "Library \"" + o.alias + "\" is imported", file, *u->imported_from);
                } else if constexpr (std::is_same_v<T, op::RemoveStyleRule>
                    || std::is_same_v<T, op::UpdateStyleRule>) {
                    return rule(o.index);
                } else if constexpr (std::is_same_v<T, op::RemoveTheme>
                    || std::is_same_v<T, op::RenameTheme>) {
                    return theme(o.name);
                } else if constexpr (std::is_same_v<T, op::UpdateTheme>) {
                    return theme(o.theme.name);
                } else if constexpr (std::is_same_v<T, op::RemoveKind>
                    || std::is_same_v<T, op::RenameKind>) {
                    return kind(o.name);
                } else if constexpr (std::is_same_v<T, op::UpdateKind>) {
                    return kind(o.kind.name);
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

    if (std::holds_alternative<op::AddImport>(op) || std::holds_alternative<op::RemoveImport>(op)) {
        return update_import(source, parsed, op, options);
    }
    if (holds<op::AddImport, op::RemoveImport>(op)) {
        return Error { "A file is imported, or no longer, by an edit of its own" };
    }
    if (std::holds_alternative<op::Batch>(op) && holds<op::RenameLibrary>(op)) {
        return Error { "A library gets another alias by an edit of its own" };
    }

    auto applied = apply_operation(parsed.model, op);
    if (!applied) {
        return applied.error();
    }
    if (auto why = library_problem(op)) {
        return Error { std::move(*why) };
    }
    if (auto why = name_in_use(source, parsed, op)) {
        return Error { std::move(*why) };
    }
    if (declares_a_kind(op)) {
        if (auto why = library_kind_problem(parsed.model, *applied)) {
            return Error { std::move(*why) };
        }
    }
    Model expected = std::move(*applied);
    // A route or a connector that names a line among others between the same ends names it by its
    // name: the lines take one, in the model and, after the steps, in the text.
    op::RenameRelationships names = LineNamer(expected).name_routed_lines();
    if (!names.renames.empty()) {
        if (NameSet others = names_on_error_lines(source, parsed); !others.empty()) {
            names = LineNamer(expected, std::move(others)).name_routed_lines();
        }
    }
    if (!names.renames.empty() && !apply_in_place(expected, names)) {
        names.renames.clear();
    }
    std::vector<Operation> steps;
    if (const auto* batch = std::get_if<op::Batch>(&op)) {
        // A removal in a batch is written in steps too, worked out against the model as it is
        // there, after the steps before it. Two scans first: when no step removes anything, or the
        // model has no line on a line and nothing on one (most) and no step puts one there, no step
        // has steps, and no model is kept.
        if (std::ranges::none_of(batch->operations, patching::removes)
            || (!parsed.model.named_by([](std::string_view) { return true; })
                && !patching::puts_on_a_line(op))) {
            steps = batch->operations;
        } else {
            Model at
                = parsed
                      .model; // shares its values: a copy costs less than the parse each step does
            for (const auto& step : batch->operations) {
                auto cascade = patching::cascade_steps(at, step);
                // The whole batch applied above, and a batch applies step by step: so does each
                // step here.
                [[maybe_unused]] auto applied_step = apply_in_place(at, step);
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
    patching::ErrorLines error_lines(source, parsed);
    const bool has_errors = !error_lines.none();
    patching::ErrorLines::Outcome errors; // after the steps so far
    for (std::size_t i = 0; i < steps.size() && minimal;) {
        const ParseResult& base = current_parse ? *current_parse : parsed;
        // A group move's steps come in runs planned against one parse, so the text is parsed once
        // per run, not once per element.
        std::size_t end = patching::run_end(steps, i);
        const bool moved = errors.mended || errors.added || errors.in_the_way;
        auto run_edits = moved && !patching::by_name(steps[i])
            ? std::nullopt
            : patching::plan_run(current, base, steps, i, end);
        if (!run_edits) {
            minimal = false;
            break;
        }
        std::vector<TextEdit> run = std::move(*run_edits);
        if (!own_refs.empty()) {
            own_refs = patching::shifted(own_refs, run);
        }
        std::string written = apply_edits(current, run);
        error_lines.follow(current, written, run, patching::rewrites(steps[i]));
        current = std::move(written);
        errors = { }; // they are in the parse before
        current_parse = parse(current, options);
        if (has_errors && end < steps.size()) {
            errors = error_lines.compare(current, *current_parse);
        }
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
            naming = patching::merge_edits(std::move(naming));
            std::string written = apply_edits(current, naming);
            error_lines.follow(
                current, written, naming, patching::ErrorLines::Rewrites::TheLinesItIsAbout);
            current = std::move(written);
            errors = { };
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
        errors = error_lines.compare(current, final_parse);
        if (errors.added || errors.in_the_way) {
            minimal = false;
        } else if (const std::string wanted = print(expected); print(final_parse.model) != wanted
            || !patching::same_attachments(final_parse.model, expected)
            || patching::other_memberships(final_parse.model, expected)) {
            const ViewId* grown = patching::view_that_can_grow(op);
            if ((grown
                    && patching::only_adds_to_view(
                        final_parse.model, expected, wanted, *grown, parsed))
                || (errors.mended
                    && patching::only_adds(final_parse.model, expected, wanted, parsed))) {
                expected = final_parse.model;
            } else {
                minimal = false;
            }
        }
    }
    // A text with errors holds lines that the model does not, and printing the model would delete
    // them: an edit that is not written where it stands is refused.
    if (!minimal && has_errors) {
        if (auto why = patching::hidden_line(source, parsed, expected)) {
            return Error { "The text could not keep this edit: " + *why };
        }
        const Diagnostic* error = errors.in_the_way;
        if (!error && errors.added) {
            return patching::would_add(*errors.added);
        }
        // The error that the edit would have mended, or that its plan stopped at, is in its way.
        error = error ? error : errors.mended;
        if (!error) {
            error
                = &patching::error_near(source, parsed, patching::written_anew(source, parsed, op));
        }
        return Error { "The text could not keep this edit while line "
            + std::to_string(patching::line_of(source, parsed, *error))
            + " has an error: " + error->message };
    }
    if (!minimal) {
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
        const std::string back = print(current_parse->model);
        if (back != current) {
            if (auto why = patching::hidden_line(source, parsed, expected)) {
                return Error { "The text could not keep this edit: " + *why };
            }
        }
        // The text had no error, so any it has now comes from the edit, such as another kind for an
        // element whose compartments that kind does not have.
        if (const Diagnostic* error = error_lines.compare(current, *current_parse).added) {
            return patching::would_add(*error);
        }
        if (back != current) {
            return Error { "The text could not keep this edit: \""
                + patching::first_other_line(current, back) + "\" would not read the same" };
        }
        edits = diff_edit(source, current);
    }
    if (holds<op::UseLibrary, op::UnuseLibrary, op::RenameLibrary, op::SetLibraryRange>(op)) {
        const ParseResult& last = current_parse ? *current_parse : parsed;
        if (auto why = library_needed(source, parsed, op, current, last)) {
            return Error { std::move(*why) };
        }
        // An imported file can import the same library, which the model only shows once the text
        // is read.
        if (!last.model.imports.empty()) {
            expected = last.model;
        }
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
