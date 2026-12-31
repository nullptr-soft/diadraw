// The source patcher's plans for `group "…" { … }` blocks: putting declarations in a new one,
// dissolving one and changing its name.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/syntax.hpp"

namespace dd::dsl::patching {

namespace {

    using Edits = std::vector<TextEdit>;

    /// The bodies of a text, each in the ones round it.
    class Bodies {
    public:
        explicit Bodies(const SourceMap& map)
        {
            for (const Span& statement : map.statements) {
                all_.push_back({ statement, std::nullopt });
            }
            for (const auto& [_, e] : map.elements) {
                if (e.body) {
                    all_.push_back({ *e.body, std::nullopt });
                }
            }
            for (const auto& [_, g] : map.groups) {
                all_.push_back({ g.body, std::nullopt });
            }
            std::ranges::sort(all_, { }, &Body::from);
            std::vector<std::size_t> open;
            for (std::size_t i = 0; i < all_.size(); ++i) {
                while (!open.empty() && all_[open.back()].span.to <= all_[i].span.from) {
                    open.pop_back();
                }
                if (!open.empty()) {
                    all_[i].round = open.back();
                }
                open.push_back(i);
            }
        }

        /// The innermost one that `at` is in, or null.
        [[nodiscard]] const Span* round(std::size_t at) const
        {
            const auto after = std::ranges::lower_bound(all_, at, { }, &Body::from);
            if (after == all_.begin()) {
                return nullptr;
            }
            const Body* body = &*std::prev(after);
            while (body && body->span.to <= at) {
                body = body->round ? &all_[*body->round] : nullptr;
            }
            return body ? &body->span : nullptr;
        }

    private:
        /// A body, and the index of the one it is in.
        struct Body {
            Span span;
            std::optional<std::size_t> round;
            [[nodiscard]] std::size_t from() const { return span.from; }
        };
        std::vector<Body> all_; ///< in source order
    };

    /// How a body indents: `step` is how much deeper than the line of its `{` its statements stand,
    /// and `own` where the lines stand that a declaration of it, now sharing one, goes on.
    struct Indents {
        std::string step;
        std::string own;
    };

    /// The indents for the declaration at `at`, whose line stands at `line`.
    Indents indents_at(
        std::string_view src, const Bodies& bodies, std::size_t at, const std::string& line)
    {
        const Span* body = bodies.round(at);
        const std::string outer = body ? indent_of(src, body->from) : std::string();
        std::string step = line.size() > outer.size() && line.starts_with(outer)
            ? line.substr(outer.size())
            : std::string(kBodyIndent);
        // Deeper only when the body starts on that line: under a statement, a line that stands
        // deeper goes on with it.
        std::string own = body && body->from >= line_start(src, at) ? line + step : line;
        return { std::move(step), std::move(own) };
    }

    /// Where the text that ends at `at` ends without the blanks there, when it is no indentation.
    std::size_t without_blanks(std::string_view src, std::size_t at)
    {
        const std::size_t line = line_start(src, at);
        return line + trim_end(src.substr(line, at - line)).size();
    }

    /// Puts `spans` in source order. False when one is in another.
    bool side_by_side(std::vector<Span>& spans)
    {
        std::ranges::sort(spans, { }, &Span::from);
        return std::ranges::adjacent_find(spans, [](const Span& a, const Span& b) {
            return b.from < a.to;
        }) == spans.end();
    }

} // namespace

Plan plan_group_elements(
    std::string_view src, const ParseResult& parsed, const op::GroupElements& o)
{
    const SourceMap& map = parsed.source_map;
    std::vector<Span> spans;
    spans.reserve(o.elements.size() + o.nested.size());
    for (const ElementId& id : o.elements) {
        const auto e = map.elements.find(id);
        if (e == map.elements.end()) {
            return std::nullopt;
        }
        spans.push_back(e->second.decl);
    }
    for (const GroupId& id : o.nested) {
        const auto g = map.groups.find(id);
        if (g == map.groups.end()) {
            return std::nullopt;
        }
        spans.push_back(g->second.decl);
    }
    if (spans.empty()) {
        return std::nullopt; // an empty group: nothing says where it goes
    }
    if (!side_by_side(spans)) {
        return std::nullopt;
    }
    const std::vector<Run> runs = runs_of(src, spans);
    const Run& first = runs.front();
    const std::string head = "group " + quote(o.group.name) + " {";
    const std::string base = indent_of(src, first.first.from);
    const Indents indents = indents_at(src, Bodies(map), first.first.from, base);
    const std::string& at = indents.own;
    // In a body on one line, the block stays on it when it can.
    const std::string_view declared
        = src.substr(first.first.from, first.first.to - first.first.from);
    if (!first.own_lines && runs.size() == 1 && declared.find('\n') == std::string_view::npos) {
        return Edits { { first.first.from, first.first.from, head + " " },
            { first.first.to, first.first.to, " }" } };
    }
    const std::string inside = at + indents.step;

    std::vector<TextEdit> edits;
    std::string gathered; // what comes to the first run
    for (auto run = std::next(runs.begin()); run != runs.end(); ++run) {
        gathered += lines_at(src, *run, inside);
        edits.push_back(without(src, *run));
    }
    if (first.own_lines) {
        std::vector<TextEdit> deeper = reindented(src, first.lines, first.lines.from, base, inside);
        const std::string opening = at + head + "\n";
        if (deeper.front().from == first.lines.from) {
            deeper.front().insert.insert(0, opening); // one edit, as both are at one place
        } else {
            edits.push_back({ u32(first.lines.from), u32(first.lines.from), opening });
        }
        append(edits, std::move(deeper));
        edits.push_back({ u32(first.lines.to), u32(first.lines.to), gathered + at + "}\n" });
    } else {
        const std::size_t from = without_blanks(src, first.first.from);
        edits.push_back({ u32(from), first.first.to,
            (from == line_start(src, from) ? "" : "\n") + at + head + "\n"
                + lines_at(src, first, inside) + gathered + at + "}" });
    }
    return merge_edits(std::move(edits));
}

namespace {

    /// The comments that are all in `at`.
    std::vector<std::string_view> comments_in(
        std::string_view src, const std::vector<Comment>& comments, const Lines& at)
    {
        std::vector<std::string_view> out;
        for (auto c = std::ranges::lower_bound(comments, at.from, { }, &Comment::from);
            c != comments.end() && c->to <= at.to; ++c) {
            out.push_back(src.substr(c->from, c->to - c->from));
        }
        return out;
    }

    /// The edit that dissolves the block at `decl`, whose braces are on one line with `inner`
    /// between them, below or beside `comments`.
    TextEdit dissolved_on_its_line(std::string_view src, const Bodies& bodies, const Span& decl,
        const std::vector<std::string_view>& comments, std::string_view inner)
    {
        const std::optional<std::string_view> after = rest_of_line(src, decl);
        const bool ends_the_line = after && trim(*after).empty();
        if (inner.empty() && comments.empty()) {
            if (ends_the_line && trim(start_of_line(src, decl)).empty()) {
                return cut(src, { line_start(src, decl.from), next_line(src, decl.to) });
            }
            if (!after || ends_the_line) {
                return deletion(src, decl);
            }
            // The comment beside it takes its place.
            const std::size_t note = line_end(src, decl.to) - after->size();
            return { decl.from, u32(note + after->find_first_not_of(" \t")), "" };
        }
        const std::string at = indents_at(src, bodies, decl.from, indent_of(src, decl.from)).own;
        std::string text;
        for (const std::string_view comment : comments) {
            text.append(comment).append(comment.starts_with("//") ? "\n" + at : " ");
        }
        text.append(inner);
        return { decl.from, decl.to, ends_the_line ? std::string(trim_end(text)) : text };
    }

    /// Edits that dissolve the block at `found`, or nothing when it is cut short.
    Plan dissolved(std::string_view src, const ParseResult& parsed, const Bodies& bodies,
        const GroupSource& found)
    {
        const auto& [decl, label, body] = found;
        if (body.to < body.from + 2 || src[body.to - 1] != '}') {
            return std::nullopt; // cut short
        }
        const std::size_t open = body.from + 1;
        const std::size_t close = body.to - 1;
        const std::string base = indent_of(src, decl.from);
        // The comments of the lines that go: before the `{` and, in a body on several lines, after
        // it.
        const bool one_line = src.substr(open, close - open).find('\n') == std::string_view::npos;
        const std::size_t body_lines = one_line ? open : next_line(src, open);
        const std::string_view beside = one_line
            ? std::string_view()
            : trim(src.substr(open, body_lines - open)); // what follows the `{` on its line
        const bool beside_is_comment = blanks_and_comments(beside);
        const std::vector<std::string_view> comments = comments_in(
            src, parsed.tree.comments, { decl.from, beside_is_comment ? body_lines : open });
        if (one_line) {
            return Edits { dissolved_on_its_line(
                src, bodies, decl, comments, trim(src.substr(open, close - open))) };
        }

        const std::size_t last_line = line_start(src, close);
        const std::string_view last = trim(src.substr(last_line, close - last_line));
        // Without the blank lines next to the braces, and with what is before the last one.
        Lines inner { body_lines, last.empty() ? last_line : close };
        while (inner.from < inner.to
            && trim(src.substr(inner.from, next_line(src, inner.from) - inner.from)).empty()) {
            inner.from = next_line(src, inner.from);
        }
        while (inner.from < inner.to) {
            const std::size_t above = line_start(src, inner.to - 1);
            if (!trim(src.substr(above, inner.to - above)).empty()) {
                break;
            }
            inner.to = above;
        }
        // When no statement starts a line, what the lines go on with is on the line of the `{`, or
        // they are all comments.
        const std::string was
            = statement_indent(src, body, close)
                  .value_or(beside_is_comment ? indent_of(src, inner.from) : base);
        const std::optional<std::string_view> after = rest_of_line(src, decl);
        const bool first_on_its_line = trim(start_of_line(src, decl)).empty();
        if (beside_is_comment && last.empty() && first_on_its_line && after) {
            if (inner.from >= inner.to && comments.empty() && trim(*after).empty()) {
                return Edits { cut(src, { line_start(src, decl.from), next_line(src, close) }) };
            }
            std::string above;
            for (const std::string_view comment : comments) {
                above.append(base).append(comment).append("\n");
            }
            std::vector<TextEdit> edits { { u32(line_start(src, decl.from)), u32(inner.from),
                above } };
            append(edits, reindented(src, inner, open, was, base));
            const std::string_view note = trim(*after);
            edits.push_back({ u32(inner.to), u32(next_line(src, close)),
                note.empty() ? std::string() : base + std::string(note) + "\n" });
            return merge_edits(std::move(edits));
        }

        // Braces that share their lines with statements: what the block holds goes on lines of its
        // own.
        const std::string at = indents_at(src, bodies, decl.from, base).own;
        std::string text;
        for (const std::string_view comment : comments) {
            text.append("\n").append(at).append(comment);
        }
        if (!beside_is_comment) {
            text.append("\n").append(at).append(beside);
        }
        if (inner.from < inner.to) {
            const std::string held = read_with(src, inner, reindented(src, inner, open, was, at));
            text.append("\n").append(trim_end(held));
        }
        const std::size_t from = without_blanks(src, decl.from);
        if (from == line_start(src, from)) {
            text.erase(0, std::min<std::size_t>(1, text.size())); // the line break before the first
        }
        std::size_t to = decl.to;
        if (!blank_or_comment(src.substr(to, line_end(src, to) - to))) {
            // Another `}`, for one: on a line of its own.
            text.append("\n").append(base);
            while (to < src.size() && (src[to] == ' ' || src[to] == '\t')) {
                ++to;
            }
        }
        return Edits { { u32(from), u32(to), std::move(text) } };
    }

    /// Whether what stays of the block at `found`, or above it, ends in a comment with a line of
    /// its own.
    bool leaves_a_comment(std::string_view src, const GroupSource& found)
    {
        const auto& [decl, label, body] = found;
        const std::string_view before = trim(start_of_line(src, decl));
        const std::string_view note = trim(rest_of_line(src, decl).value_or(""));
        const std::string_view inside = src.substr(body.from + 1, body.to - body.from - 2);
        if (blanks_and_comments(inside)) {
            if (before.empty()) {
                const std::size_t line = line_start(src, decl.from);
                if (comments_above(src, line) < line) {
                    return true;
                }
            } else if (!blanks_and_comments(before)) {
                return false; // the comment goes beside what the block shared its line with
            }
            const std::string_view of_head = trim(src.substr(label.to, body.from - label.to));
            return !before.empty() || !of_head.empty() || !trim(inside).empty() || !note.empty();
        }
        std::size_t end = line_start(src, body.to - 1);
        if (!before.empty() || end <= body.from || !trim(src.substr(end, body.to - 1 - end)).empty()
            || !blanks_and_comments(inside.substr(0, inside.find('\n')))) {
            return false; // a brace shares its line with a statement
        }
        while (trim(src.substr(line_start(src, end - 1), end - line_start(src, end - 1))).empty()) {
            end = line_start(src, end - 1); // blank lines above the `}`, which go
        }
        return !note.empty() || comments_above(src, end) < end;
    }

} // namespace

Plan plan_ungroup(std::string_view src, const ParseResult& parsed, const op::Ungroup& o)
{
    std::vector<const GroupSource*> found;
    std::vector<Span> spans;
    for (const GroupId& id : o.ids) {
        const auto source = parsed.source_map.groups.find(id);
        if (source == parsed.source_map.groups.end()) {
            return std::nullopt;
        }
        found.push_back(&source->second);
        spans.push_back(source->second.decl);
    }
    if (!side_by_side(spans)) {
        return std::nullopt;
    }
    const Bodies bodies(parsed.source_map);
    std::vector<TextEdit> edits;
    for (const GroupSource* group : found) {
        auto one = dissolved(src, parsed, bodies, *group);
        if (!one) {
            return std::nullopt;
        }
        append(edits, std::move(*one));
        if (!o.emptied) {
            continue;
        }
        // A comment that stays is not about what comes next: a blank line keeps them apart.
        const std::size_t next = next_line(src, group->decl.to);
        const std::string_view below = trim(src.substr(next, line_end(src, next) - next));
        if (rest_of_line(src, group->decl) && !below.empty() && !below.starts_with('}')
            && leaves_a_comment(src, *group)) {
            edits.push_back({ u32(next), u32(next), "\n" });
        }
    }
    return merge_edits(std::move(edits));
}

Plan plan_rename_group(const ParseResult& parsed, const op::RenameGroup& o)
{
    const auto g = parsed.source_map.groups.find(o.id);
    if (g == parsed.source_map.groups.end()) {
        return std::nullopt;
    }
    return Edits { { g->second.label.from, g->second.label.to, quote(o.name) } };
}

} // namespace dd::dsl::patching
