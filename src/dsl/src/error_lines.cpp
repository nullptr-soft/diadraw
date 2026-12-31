#include "error_lines.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"

#include "patching.hpp"

namespace dd::dsl::patching {

namespace {

    using Errors = std::vector<const Diagnostic*>;

    /// Where the parser says that a statement is cut short: where the text goes on, which can
    /// be lines below the statement. A block without its `}` is not one.
    void cut_short(const Node& parent, std::set<std::uint32_t>& out)
    {
        const bool block
            = !parent.children.empty() && parent.children.front().type == NodeType::Punct;
        for (const Node& child : parent.children) {
            if (child.type == NodeType::Error && child.from == child.to && !block) {
                out.insert(child.from);
            }
            cut_short(child, out);
        }
    }

    /// The last character before `at` that is neither a blank nor in a comment, or `at` when
    /// that is on the line of `at`, or there is none.
    std::size_t end_of_statement(
        std::string_view text, const std::vector<Comment>& comments, std::size_t at)
    {
        auto comment = std::ranges::lower_bound(comments, at, { }, &Comment::from);
        std::size_t to = at;
        for (;;) {
            to = trim_end(text.substr(0, to)).size();
            if (comment == comments.begin() || std::prev(comment)->to < to) {
                break;
            }
            --comment;
            to = comment->from;
        }
        return to == 0 || to > line_start(text, at) ? at : to - 1;
    }

    /// The message without what changes as the text around the error does: the hint after it,
    /// with another name to use, what the missing `}` goes before, and what stands where the
    /// rest of `a ->` should.
    std::string_view what_is_wrong(const Diagnostic& d)
    {
        std::string_view message = d.message;
        for (const std::string_view tail : { "; ", ": add }", ", found " }) {
            message = message.substr(0, message.find(tail));
        }
        return message;
    }

    /// Takes out of `errors` those that `known` has too, one for one, and returns what `known`
    /// has besides, in order.
    Errors drop_known(Errors& errors, const Errors& known)
    {
        std::multimap<std::string_view, const Diagnostic*> left;
        for (const Diagnostic* d : known) {
            left.emplace(what_is_wrong(*d), d);
        }
        std::erase_if(errors, [&](const Diagnostic* d) {
            const auto same = left.find(what_is_wrong(*d));
            if (same == left.end()) {
                return false;
            }
            left.erase(same);
            return true;
        });
        Errors rest;
        for (const auto& [_, d] : left) {
            rest.push_back(d);
        }
        std::ranges::stable_sort(rest, { }, [](const Diagnostic* d) { return d->span.from; });
        return rest;
    }

    /// The names and texts that the error quotes.
    std::vector<std::string_view> quoted_in(const Diagnostic& d)
    {
        std::vector<std::string_view> out;
        std::string_view rest = what_is_wrong(d);
        for (;;) {
            const std::size_t open = rest.find('"');
            const std::size_t close
                = open == std::string_view::npos ? open : rest.find('"', open + 1);
            if (close == std::string_view::npos) {
                return out;
            }
            out.push_back(rest.substr(open + 1, close - open - 1));
            rest.remove_prefix(close + 1);
        }
    }

    /// The errors alone.
    Errors without_places(std::span<const ErrorAt> errors)
    {
        Errors out;
        for (const ErrorAt& e : errors) {
            out.push_back(e.error);
        }
        return out;
    }

    /// Every name of something in `model`, as a line of its text can write it: an element's id,
    /// and that without the names of what it is in.
    NameSet names_of(const Model& model)
    {
        NameSet out;
        for (const Element& e : model.elements) {
            std::string_view id = e.id;
            out.emplace(id);
            for (auto dot = id.find('.'); dot != std::string_view::npos; dot = id.find('.')) {
                id.remove_prefix(dot + 1);
                out.emplace(id);
            }
        }
        auto add = [&](const auto& items) {
            for (const auto& item : items) {
                out.insert(item.id);
            }
        };
        add(model.scenarios);
        add(model.relationships);
        add(model.groups);
        add(model.views);
        for (const View& view : model.views) {
            for (const Decoration& d : view.decorations) {
                if (d.name) {
                    out.insert(*d.name);
                }
            }
        }
        return out;
    }

    /// Whether `s` is empty or only white space.
    bool blank(std::string_view s) { return trim(s).empty(); }

    /// From the start of the line `from` is on to the end of the line `to` is on.
    Span whole_lines(std::string_view text, std::size_t from, std::size_t to)
    {
        return { u32(from == 0 ? 0 : line_start(text, from)), u32(line_end(text, to)) };
    }

    /// Where a line that is not blank starts, after its indentation.
    std::size_t start_of(std::string_view text, Span line)
    {
        const std::string_view whole = text.substr(line.from, line.to - line.from);
        return line.from + whole.find(trim(whole));
    }

    /// What `edits` leave of a text and what they write, by where each is in the new text.
    struct Pieces {
        struct Kept {
            std::size_t from, to; ///< in the old text
            std::size_t at; ///< in the new one
        };
        struct Written {
            std::size_t from, to; ///< what it replaces, in the old text
            std::size_t at, size; ///< in the new one
        };
        std::vector<Kept> kept;
        std::vector<Written> written;
    };

    /// Walks the edits in source order, and keeps count of where the new text has got to.
    Pieces pieces(std::size_t size, std::span<const TextEdit> edits)
    {
        Pieces out;
        std::size_t from = 0;
        std::size_t at = 0;
        for (const TextEdit* e : as_written(edits)) {
            if (from < e->from) {
                out.kept.push_back({ from, e->from, at });
                at += e->from - from;
            }
            out.written.push_back({ e->from, e->to, at, e->insert.size() });
            at += e->insert.size();
            from = std::max<std::size_t>(from, e->to);
        }
        if (from < size) {
            out.kept.push_back({ from, size, at });
        }
        return out;
    }

    /// Finds `errors`, of the line `was` of `before`, again where the edits left them, and
    /// tells which of them the edits cut in two and which lost its place, if any. `kept` and
    /// `written` are what of the text and of the edits reaches into the line.
    std::pair<const Diagnostic*, const Diagnostic*> move_errors(std::vector<ErrorAt>& errors,
        Span was, std::string_view before, std::span<const Pieces::Kept> kept,
        std::span<const Pieces::Written> written, bool about_others)
    {
        const Diagnostic* cut = nullptr;
        const Diagnostic* replaced = nullptr;
        const std::size_t starts = start_of(before, was);
        for (const auto& w : written) {
            // Without its start, what is left of the line says nothing.
            if (about_others && w.size == 0 && w.from <= starts && w.to > starts) {
                cut = errors.front().error;
            }
            for (const ErrorAt& e : errors) {
                // In the name that has the error, before that: `sys.` of `sys.*`.
                if (e.at && w.to == *e.at && *e.at > was.from && before[*e.at - 1] == '.') {
                    cut = e.error;
                }
            }
        }
        for (ErrorAt& e : errors) {
            if (!e.at) {
                continue;
            }
            const auto stays = std::ranges::find_if(
                kept, [&](const auto& k) { return k.from <= *e.at && *e.at < k.to; });
            if (stays != kept.end()) {
                e.at = stays->at + (*e.at - stays->from);
                continue;
            }
            // A name that another takes the place of is still where the error is.
            const auto over = std::ranges::find_if(
                written, [&](const auto& w) { return w.from == *e.at && w.size > 0; });
            e.at = over == written.end() ? std::nullopt : std::optional(over->at);
            replaced = about_others ? e.error : replaced;
        }
        return { cut, replaced };
    }

    /// The lines that edits wrote, by what each says: a statement that moves is written
    /// elsewhere.
    std::multimap<std::string_view, Span> lines_written(
        std::string_view text, const std::vector<Pieces::Written>& written)
    {
        std::multimap<std::string_view, Span> out;
        for (const auto& w : written) {
            for (std::size_t at = w.at, end = w.at + w.size; at < end;) {
                const Span line = whole_lines(text, at, at);
                out.emplace(trim(text.substr(line.from, line.to - line.from)), line);
                at = line.to + std::size_t { 1 };
            }
        }
        return out;
    }

} // namespace

std::vector<const TextEdit*> as_written(std::span<const TextEdit> edits)
{
    std::vector<const TextEdit*> out;
    out.reserve(edits.size());
    for (const TextEdit& e : std::views::reverse(edits)) {
        out.push_back(&e);
    }
    std::ranges::stable_sort(out, { }, [](const TextEdit* e) { return e->from; });
    return out;
}

std::vector<ErrorAt> errors_of(std::string_view text, const ParseResult& parsed)
{
    std::vector<ErrorAt> out;
    for (const Diagnostic& d : parsed.diagnostics) {
        if (d.severity == Severity::Error) {
            out.push_back({ &d, d.span.from });
        }
    }
    if (out.empty()) {
        return out;
    }
    std::set<std::uint32_t> cut;
    cut_short(parsed.tree.root, cut);
    for (ErrorAt& e : out) {
        // Of the errors at one place, the parser's is the first.
        if (cut.erase(e.error->span.from) > 0) {
            e.at = end_of_statement(text, parsed.tree.comments, *e.at);
        }
    }
    std::ranges::stable_sort(out, { }, [](const ErrorAt& e) { return *e.at; });
    return out;
}

std::size_t line_of(std::string_view text, const ParseResult& parsed, const Diagnostic& error)
{
    const auto errors = errors_of(text, parsed);
    const auto found = std::ranges::find(errors, &error, &ErrorAt::error);
    const std::size_t at = found == errors.end() ? error.span.from : *found->at;
    return 1 + static_cast<std::size_t>(std::ranges::count(text.substr(0, at), '\n'));
}

/// Groups the errors by line, so that several on one line are followed together.
ErrorLines::ErrorLines(std::string_view text, const ParseResult& parsed)
    : parsed_(&parsed)
{
    for (const ErrorAt& e : errors_of(text, parsed)) {
        const std::size_t at = *e.at;
        if (at >= text.size()) {
            at_end_.push_back(e.error);
        } else if (!lines_.empty() && at <= lines_.back().span.to) {
            lines_.back().errors.push_back(e);
        } else {
            // From the line before it, so that many errors do not read one long line many
            // times.
            const std::size_t past = lines_.empty() ? 0 : lines_.back().span.to + std::size_t { 1 };
            const auto nl = text.substr(past, at - past).rfind('\n');
            const std::size_t from = nl == std::string_view::npos ? past : past + nl + 1;
            const Span line { u32(from), u32(line_end(text, at)) };
            lines_.push_back({ .span = line, .head = head_of(text, line), .errors = { e } });
        }
    }
}

/// The start of the statement a line goes on with, found by going up line by line, or nothing for a
/// line that starts one. When the line right above is the last in the list, its answer is taken.
std::optional<std::size_t> ErrorLines::head_of(std::string_view text, Span line) const
{
    const auto& continued = parsed_->tree.continued_lines;
    const auto& comments = parsed_->tree.comments;
    // Where the first word of the line from `from` to `to` is, or `to` without one.
    auto first_word = [&](std::size_t from, std::size_t to) {
        for (;;) {
            const std::string_view rest = text.substr(from, to - from);
            from = blank(rest) ? to : from + rest.find(trim(rest));
            const auto comment = std::ranges::upper_bound(comments, from, { }, &Comment::from);
            if (from == to || comment == comments.begin() || std::prev(comment)->to <= from) {
                return from;
            }
            from = std::min<std::size_t>(std::prev(comment)->to, to);
        }
    };
    if (!std::ranges::binary_search(continued, first_word(line.from, line.to))) {
        return std::nullopt;
    }
    for (std::size_t to = line.from; to > 0;) {
        // One that goes on with the statement too has its start already.
        if (!lines_.empty() && lines_.back().span.to < to && lines_.back().head
            && line_start(text, to - 1) == lines_.back().span.from) {
            return lines_.back().head;
        }
        const std::size_t from = line_start(text, to - 1);
        const std::size_t word = first_word(from, to - 1);
        if (word < to - 1 && !std::ranges::binary_search(continued, word)) {
            return word;
        }
        to = from;
    }
    return std::nullopt;
}

void ErrorLines::follow(std::string_view before, std::string_view after,
    std::span<const TextEdit> edits, Rewrites rewrites)
{
    if (lines_.empty() || edits.empty()) {
        return;
    }
    const bool about_others = rewrites == Rewrites::OtherLines;
    const Pieces now = pieces(before.size(), edits);
    std::optional<std::multimap<std::string_view, Span>> moved;
    std::vector<Line> found;
    found.reserve(lines_.size());
    // Whether the statement that the line goes on with is still there, wherever that is now.
    auto has_head = [&](Line& line) {
        if (!line.head) {
            return true;
        }
        const std::size_t head = *line.head;
        const auto stays = std::ranges::upper_bound(now.kept, head, { }, &Pieces::Kept::from);
        if (stays != now.kept.begin() && head < std::prev(stays)->to) {
            line.head = std::prev(stays)->at + (head - std::prev(stays)->from);
            return true;
        }
        const auto here = std::ranges::equal_range(now.written, head, { }, &Pieces::Written::from);
        const auto over = std::ranges::find_if(here, [](const auto& w) { return w.size > 0; });
        line.head = over == here.end() ? std::nullopt : std::optional(over->at);
        return line.head.has_value();
    };
    auto kept = now.kept.begin();
    auto written = now.written.begin();
    for (Line& line : lines_) {
        const Span was = line.span;
        // The first piece and the first edit that reach into the line.
        while (kept != now.kept.end() && kept->to <= was.from) {
            ++kept;
        }
        while (written != now.written.end() && written->to <= was.from) {
            ++written;
        }
        if (kept != now.kept.end() && kept->from <= was.from && kept->to >= was.to) {
            const std::size_t at = kept->at + (was.from - kept->from);
            const std::size_t end = at + (was.to - was.from);
            if ((at == 0 || after[at - 1] == '\n') && (end == after.size() || after[end] == '\n')) {
                line.span = { u32(at), u32(end) };
                for (ErrorAt& e : line.errors) {
                    if (e.at) {
                        e.at = at + (*e.at - was.from);
                    }
                }
                if (!has_head(line) && !line.cut) {
                    line.cut = line.errors.front().error;
                }
                found.push_back(std::move(line));
                continue;
            }
        }
        auto past = [&](const auto& piece) { return piece.from >= was.to; };
        const std::span kept_here(kept, std::find_if(kept, now.kept.end(), past));
        const std::span written_here(written, std::find_if(written, now.written.end(), past));
        // What is left of the line, or else what is written in its place.
        std::optional<Span> in;
        auto reach = [&](std::size_t from, std::size_t to) {
            const Span lines = whole_lines(after, from, to);
            in = in ? Span { std::min(in->from, lines.from), std::max(in->to, lines.to) } : lines;
        };
        for (const auto& k : kept_here) {
            const std::size_t from = std::max<std::size_t>(k.from, was.from);
            const std::size_t to = std::min<std::size_t>(k.to, was.to);
            if (!blank(before.substr(from, to - from))) {
                reach(k.at + (from - k.from), k.at + (to - k.from));
            }
        }
        if (!in) {
            if (!moved) {
                moved = lines_written(after, now.written);
            }
            const auto same = moved->find(trim(before.substr(was.from, was.to - was.from)));
            if (same != moved->end()) {
                const std::size_t from = start_of(before, was);
                line.span = same->second;
                line.head.reset();
                moved->erase(same);
                for (ErrorAt& e : line.errors) {
                    if (e.at) {
                        e.at = start_of(after, line.span) + (std::max(*e.at, from) - from);
                    }
                }
                found.push_back(std::move(line));
                continue;
            }
            for (const auto& w : written_here) {
                if (w.size > 0) {
                    reach(w.at, w.at + w.size);
                }
            }
        }
        if (!in) {
            for (const ErrorAt& e : line.errors) {
                deleted_.push_back(e.error);
            }
            continue;
        }
        line.span = *in;
        const bool headless = !has_head(line);
        const auto [cut, replaced]
            = move_errors(line.errors, was, before, kept_here, written_here, about_others);
        line.cut = line.cut ? line.cut : headless ? line.errors.front().error : cut;
        line.replaced = line.replaced ? line.replaced : replaced;
        found.push_back(std::move(line));
    }
    std::ranges::stable_sort(found, { }, [](const Line& line) { return line.span.from; });
    lines_.clear();
    for (Line& line : found) {
        if (lines_.empty() || lines_.back().span.to < line.span.from) {
            lines_.push_back(std::move(line));
            continue;
        }
        // Two lines that the edits made one.
        Line& last = lines_.back();
        last.span.to = std::max(last.span.to, line.span.to);
        last.errors.insert(last.errors.end(), line.errors.begin(), line.errors.end());
        last.head = last.head ? last.head : line.head;
        last.cut = last.cut ? last.cut : line.cut;
        last.replaced = last.replaced ? last.replaced : line.replaced;
    }
}

bool ErrorLines::others(const Line& line, std::span<const ErrorAt> found)
{
    if (std::ranges::equal(found, line.errors, [](const ErrorAt& a, const ErrorAt& b) {
            return a.error->message == b.error->message;
        })) {
        return false; // most lines
    }
    struct Had {
        std::optional<std::size_t> at;
        std::vector<std::string_view> names;
    };
    std::multimap<std::string_view, Had> had;
    std::set<std::string_view> quoted;
    for (const ErrorAt& e : line.errors) {
        auto names = quoted_in(*e.error);
        quoted.insert(names.begin(), names.end());
        had.emplace(what_is_wrong(*e.error), Had { e.at, std::move(names) });
    }
    std::vector<const ErrorAt*> rest;
    for (const ErrorAt& e : found) {
        const auto same = had.find(what_is_wrong(*e.error));
        if (same == had.end()) {
            rest.push_back(&e);
        } else {
            had.erase(same);
        }
    }
    for (const ErrorAt* e : rest) {
        const auto names = quoted_in(*e->error);
        // `b` of `b -> zed`, once the edit took `b` away.
        for (const std::string_view name : names) {
            if (quoted.contains(name)) {
                continue;
            }
            if (!names_) {
                names_ = names_of(parsed_->model);
            }
            if (names_->contains(name)) {
                return true;
            }
        }
        // One where another stood, or of the same names in other words: `Unknown element or
        // line "a"`, once a line of the text has a name.
        const auto same = std::ranges::find_if(had, [&](const auto& known) {
            const Had& was = known.second;
            return (e->at && was.at == e->at) || (!names.empty() && was.names == names);
        });
        if (same == had.end()) {
            return true;
        }
        had.erase(same);
    }
    return false;
}

/// Goes through the errors of the edited text and the lines side by side, both being in source
/// order. An error on a line that had none is new, unless another line lost the same one or it was
/// on a line the edits deleted: then it only moved.
ErrorLines::Outcome ErrorLines::compare(std::string_view text, const ParseResult& parsed)
{
    Outcome out;
    Errors gone;
    std::vector<ErrorAt> found; // on the line looked at
    auto finish = [&](const Line& line) {
        const bool fewer = found.size() < line.errors.size();
        const Diagnostic* in_the_way = line.cut ? line.cut : fewer ? line.replaced : nullptr;
        if (!in_the_way && (found.size() > line.errors.size() || others(line, found))) {
            in_the_way = line.errors.front().error;
        }
        if (in_the_way && !out.in_the_way) {
            out.in_the_way = in_the_way;
        }
        if (fewer) {
            Errors had = without_places(line.errors);
            drop_known(had, without_places(found));
            gone.insert(gone.end(), had.begin(), had.end());
        }
        found.clear();
    };
    Errors strays; // on lines that had none
    Errors at_end;
    auto line = lines_.begin();
    for (const ErrorAt& e : errors_of(text, parsed)) {
        if (*e.at >= text.size()) {
            at_end.push_back(e.error);
            continue;
        }
        for (; line != lines_.end() && line->span.to < *e.at; ++line) {
            finish(*line);
        }
        if (line != lines_.end() && line->span.from <= *e.at) {
            found.push_back(e);
        } else {
            strays.push_back(e.error);
        }
    }
    for (; line != lines_.end(); ++line) {
        finish(*line);
    }
    // An error about a block that ends too soon is reported where the text goes on after it,
    // whichever line that is now, or at the end.
    const Errors ended = drop_known(at_end, at_end_);
    gone.insert(gone.end(), ended.begin(), ended.end());
    strays.insert(strays.end(), at_end.begin(), at_end.end());
    drop_known(strays, deleted_);
    gone = drop_known(strays, gone);
    out.added = strays.empty() ? nullptr : strays.front();
    out.mended = gone.empty() ? nullptr : gone.front();
    return out;
}

} // namespace dd::dsl::patching

namespace dd::dsl {

const Diagnostic* error_in(std::string_view source, const ParseResult& parsed, Span span)
{
    const auto errors = patching::errors_of(source, parsed);
    const auto first = std::ranges::find_if(
        errors, [&](const patching::ErrorAt& e) { return *e.at >= span.from && *e.at < span.to; });
    return first == errors.end() ? nullptr : first->error;
}

} // namespace dd::dsl
