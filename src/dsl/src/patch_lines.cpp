// Whole lines that move: declarations with the comments that go with them, read at another
// indentation and taken away from where they stand. The plans that put elements in a group,
// dissolve one and move an element write their lines with these.

#include "line_break.hpp"
#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/syntax.hpp"

namespace dd::dsl::patching {

namespace {

    /// How many bytes of `blanks`, whole characters, take up `width` columns, or nothing when all
    /// of them are fewer. `blanks` are what line_blanks gives, or their end.
    std::optional<std::size_t> bytes_of(std::string_view blanks, std::size_t width)
    {
        std::size_t at = 0;
        for (std::size_t columns = 0; columns < width; ++columns) {
            while (at < blanks.size() && blanks[at] == '\xEF') {
                at += 3; // a byte order mark takes no column
            }
            if (at >= blanks.size()) {
                return std::nullopt;
            }
            at += blanks[at] == '\xC2' ? 2 : 1; // a no-break space is two bytes
        }
        return at;
    }

    /// How the lines of a string or a comment go from one indentation to another, all of them
    /// alike.
    enum class Move {
        AsStatements, ///< they start with the statements' blanks, which change
        AtTheStart, ///< blanks go in front of the lines, or away from there
        Stay ///< they cannot go by as much, or the string would say something else
    };
    struct Inside {
        Lines lines; ///< those after the one it starts on
        Move move = Move::AsStatements;
    };

    /// Moves text from one indentation of its statements to another.
    class Reindent {
    public:
        Reindent(std::string_view src, std::string was, std::string now)
            : src_(src)
            , was_(std::move(was))
            , now_(std::move(now))
            , deeper_(now_.starts_with(was_))
            , less_deep_(!deeper_ && was_.starts_with(now_))
        {
            if (deeper_) {
                step_ = now_.substr(was_.size());
            } else if (less_deep_) {
                step_ = was_.substr(now_.size());
            }
            const std::string& goes = less_deep_ ? step_ : was_;
            width_ = line_indentation(goes, goes.size());
        }

        /// Edits that move `lines`. Every line goes by as much, so what it says of the line above
        /// it stays, and blank lines stay blank. `lines` go on with what starts at `start`, no
        /// place in a string or a comment.
        [[nodiscard]] std::vector<TextEdit> edits(const Lines& lines, std::size_t start) const
        {
            std::vector<TextEdit> out;
            const std::vector<Inside> insides = strings_and_comments(lines, start);
            auto next = insides.begin();
            for (std::size_t at = lines.from; at < lines.to; at = next_line(src_, at)) {
                while (next != insides.end() && next->lines.to <= at) {
                    ++next;
                }
                const bool inside = next != insides.end() && next->lines.from <= at;
                if (auto edit = moved(at, inside ? next->move : Move::AsStatements)) {
                    out.push_back(std::move(*edit));
                }
            }
            return out;
        }

    private:
        /// The blanks that the line which starts at `at` stands at.
        [[nodiscard]] std::string_view blanks(std::size_t at) const
        {
            return line_blanks(src_, line_end(src_, at));
        }
        /// Whether the line which starts at `at` has nothing on it.
        [[nodiscard]] bool is_blank(std::size_t at) const
        {
            return trim(src_.substr(at, line_end(src_, at) - at)).empty();
        }

        /// The edit that moves the line which starts at `at`, or nothing when it stays.
        [[nodiscard]] std::optional<TextEdit> moved(std::size_t at, Move move) const
        {
            if (is_blank(at) || move == Move::Stay) {
                return std::nullopt;
            }
            // The change is after the blanks it shares with the statements, which stay: tabs and
            // spaces may be mixed.
            const std::string_view here = blanks(at);
            std::size_t shared = 0;
            while (move == Move::AsStatements && shared < std::min(here.size(), was_.size())
                && here[shared] == was_[shared]) {
                ++shared;
            }
            if (deeper_) {
                return TextEdit { u32(at + shared), u32(at + shared), step_ };
            }
            if (!less_deep_) {
                const auto was = bytes_of(here, width_);
                return was ? std::optional(TextEdit { u32(at), u32(at + *was), now_ })
                           : std::nullopt;
            }
            for (const std::size_t from : { std::min(shared, now_.size()), std::size_t { 0 } }) {
                if (const auto less = bytes_of(here.substr(from), width_)) {
                    return TextEdit { u32(at + from), u32(at + from + *less), "" };
                }
            }
            return std::nullopt;
        }

        /// The strings and comments on several of `lines`, in order, that go otherwise than the
        /// statements.
        [[nodiscard]] std::vector<Inside> strings_and_comments(
            const Lines& lines, std::size_t start) const
        {
            std::vector<Inside> out;
            const std::string_view text = src_.substr(start, lines.to - start);
            const Lexed lexed = lex_source(text);
            // Only one with a line break in it: looking for the end of the line from every token
            // would take the square of a long line's length.
            auto look = [&](std::size_t from, std::size_t to) -> std::optional<Inside> {
                const std::size_t first_end = text.substr(from, to - from).find('\n');
                if (first_end == std::string_view::npos) {
                    return std::nullopt;
                }
                return Inside { { std::max(start + from + first_end + 1, lines.from),
                    start + to } };
            };
            for (const Lexeme& t : lexed.tokens) {
                if (auto inside = look(t.from, t.to)) {
                    inside->move = move_of(inside->lines);
                    if (!says_the_same(text.substr(t.from, t.to - t.from), *inside)) {
                        inside->move = Move::Stay;
                    }
                    out.push_back(*inside);
                }
            }
            for (const Comment& c : lexed.comments) {
                if (auto inside = look(c.from, c.to)) {
                    // Its last line goes with the statement that is on it.
                    if (!blanks_and_comments(text.substr(c.to, line_end(text, c.to) - c.to))) {
                        inside->lines.to = line_start(src_, inside->lines.to);
                    }
                    inside->move = move_of(inside->lines);
                    out.push_back(*inside);
                }
            }
            std::ranges::sort(out, { }, [](const Inside& i) { return i.lines.from; });
            return out;
        }

        /// How `lines` of a string or a comment go.
        [[nodiscard]] Move move_of(const Lines& lines) const
        {
            Move move = Move::AsStatements;
            for (std::size_t at = lines.from; at < lines.to; at = next_line(src_, at)) {
                const std::string_view here = blanks(at);
                if (is_blank(at) || here.starts_with(was_)) {
                    continue;
                }
                if (!deeper_ && !bytes_of(here, width_)) {
                    return Move::Stay;
                }
                move = Move::AtTheStart;
            }
            return move;
        }

        /// Whether the string `literal` says the same once the lines of it at `inside` are moved.
        [[nodiscard]] bool says_the_same(std::string_view literal, const Inside& inside) const
        {
            std::vector<TextEdit> edits;
            for (std::size_t at = inside.lines.from; at < inside.lines.to;
                at = next_line(src_, at)) {
                if (auto edit = moved(at, inside.move)) {
                    edits.push_back(std::move(*edit));
                }
            }
            const Lines whole { inside.lines.to - literal.size(), inside.lines.to };
            return unquote(literal) == unquote(read_with(src_, whole, std::move(edits)));
        }

        std::string_view src_;
        std::string was_; ///< the blanks its statements stand at
        std::string now_; ///< those they go to
        bool deeper_;
        bool less_deep_;
        std::string step_; ///< what comes in or goes, when that is all that changes
        std::size_t width_; ///< the columns that go, unless the lines go deeper
    };

    /// Whether the last thing on `line`, a line of code, is a `{`, with nothing but comments after
    /// it.
    bool opens_a_body(std::string_view line)
    {
        const Lexed lexed = lex_source(line);
        if (lexed.tokens.empty()) {
            return false;
        }
        const Lexeme& last = lexed.tokens.back();
        return line.substr(last.from, last.to - last.from) == "{";
    }

} // namespace

std::size_t next_line(std::string_view src, std::size_t at)
{
    return std::min(line_end(src, at) + 1, src.size());
}

std::optional<std::string_view> rest_of_line(std::string_view src, const Span& decl)
{
    if (const auto after = after_on_its_line(src, decl)) {
        return after;
    }
    const std::string_view after = src.substr(decl.to, line_end(src, decl.to) - decl.to);
    return blanks_and_comments(after) ? std::optional(after) : std::nullopt;
}

std::string_view start_of_line(std::string_view src, const Span& decl)
{
    const std::size_t line = line_start(src, decl.from);
    return src.substr(line, decl.from - line);
}

std::string read_with(std::string_view src, const Lines& lines, std::vector<TextEdit> edits)
{
    for (TextEdit& e : edits) {
        e.from -= u32(lines.from);
        e.to -= u32(lines.from);
    }
    return apply_edits(src.substr(lines.from, lines.to - lines.from), edits);
}

std::vector<TextEdit> reindented(
    std::string_view src, const Lines& lines, std::size_t start, std::string was, std::string now)
{
    return Reindent(src, std::move(was), std::move(now)).edits(lines, start);
}

std::vector<Run> runs_of(std::string_view src, const std::vector<Span>& spans)
{
    std::vector<Run> runs;
    for (const Span& span : spans) {
        const bool own_lines
            = blanks_and_comments(start_of_line(src, span)) && rest_of_line(src, span);
        const Lines lines { comments_above(src, line_start(src, span.from)),
            next_line(src, span.to) };
        if (own_lines && !runs.empty() && runs.back().own_lines
            && runs.back().lines.to <= lines.from
            && blanks_and_comments(
                src.substr(runs.back().lines.to, lines.from - runs.back().lines.to))) {
            runs.back().lines.to = lines.to;
        } else {
            runs.push_back({ lines, span, own_lines });
        }
    }
    return runs;
}

std::string lines_at(
    std::string_view src, const Run& run, const std::string& now, std::vector<TextEdit> edits)
{
    const Span& at = run.first;
    const std::string was = indent_of(src, at.from);
    // The lines go last in the list: a change at one place with theirs is after the blanks.
    if (run.own_lines) {
        append(edits, reindented(src, run.lines, run.lines.from, was, now));
        std::string text = read_with(src, run.lines, std::move(edits));
        if (!text.ends_with('\n')) {
            text.append(line_break(src));
        }
        return text;
    }
    const std::size_t rest = std::min<std::size_t>(next_line(src, at.from), at.to);
    append(edits, reindented(src, { rest, at.to }, at.from, was, now));
    std::string text = now + read_with(src, { at.from, at.to }, std::move(edits));
    text.append(line_break(src));
    return text;
}

TextEdit cut(std::string_view src, const Lines& lines)
{
    TextEdit e { u32(lines.from), u32(lines.to), "" };
    const std::size_t above = lines.from == 0 ? 0 : line_start(src, lines.from - 1);
    const std::string_view before = src.substr(above, lines.from - above);
    const std::string_view below = trim(src.substr(lines.to, line_end(src, lines.to) - lines.to));
    if (lines.from == 0) {
        // Nothing stands above them: the text starts with what comes after the blank lines.
        while (e.to < src.size() && trim(src.substr(e.to, line_end(src, e.to) - e.to)).empty()) {
            e.to = u32(next_line(src, e.to));
        }
    } else if (below.empty() && opens_a_body(before)) {
        e.to = u32(next_line(src, lines.to));
    } else if (trim(before).empty() && (below.empty() || below.starts_with('}'))) {
        e.from = u32(above);
    }
    return e;
}

TextEdit without(std::string_view src, const Run& run)
{
    return run.own_lines ? cut(src, run.lines) : deletion(src, run.first);
}

} // namespace dd::dsl::patching
