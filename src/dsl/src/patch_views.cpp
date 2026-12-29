// The source patcher's plan for what a view shows: its `include` and `exclude` statements.

#include "patching.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"

namespace dd::dsl::patching {

namespace {

    /// A selector the text has, and whether it stays.
    struct WrittenSelector {
        const SelectorSource* source;
        bool kept = false;
    };
    /// One `include` or `exclude` statement's selectors.
    using WrittenList = std::vector<WrittenSelector>;

    /// What one of a view's lists needs besides the edits of its own statements.
    struct ListPlan {
        /// Its last statement that stays, if any.
        std::optional<Span> last;
        /// Statements to add after it.
        std::vector<std::string> added;
    };

    /// Whether a statement holds a word besides its keyword and `list`: a name that is an error,
    /// which is not in the model and stays in the text.
    bool holds_more(std::string_view src, const WrittenList& list)
    {
        const Span statement = list.front().source->statement;
        const Lexed lexed = lex_source(src.substr(statement.from, statement.to - statement.from));
        std::size_t at = 0;
        for (std::size_t i = 1; i < lexed.tokens.size(); ++i) { // after the keyword
            const std::size_t from = statement.from + lexed.tokens[i].from;
            while (at < list.size() && list[at].source->span.to <= from) {
                ++at;
            }
            if (at == list.size() || from < list[at].source->span.from) {
                return true;
            }
        }
        return false;
    }

    /// The edits that make the `include` (or `exclude`) statements of a view list `after`; nothing
    /// when the text does not have the lists the model has.
    std::optional<ListPlan> plan_list(std::string_view src, const Printer& printer,
        const View& view, const ViewSource& source, bool include,
        const std::vector<Selector>& after, std::vector<TextEdit>& edits)
    {
        const std::vector<Selector>& before = include ? view.include : view.exclude;
        std::vector<WrittenList> lists;
        std::size_t written = 0;
        for (const auto& s : source.selectors) {
            if (s.include != include) {
                continue;
            }
            if (written == before.size() || before[written] != s.selector) {
                return std::nullopt;
            }
            ++written;
            if (lists.empty() || lists.back().front().source->statement.from != s.statement.from) {
                lists.emplace_back();
            }
            lists.back().push_back({ &s });
        }
        ListPlan out;
        if (before == after) {
            if (!lists.empty()) {
                out.last = lists.back().front().source->statement;
            }
            return out;
        }
        // The selectors that stay, in the order both have them.
        std::size_t kept = 0;
        const SelectorSource* last = nullptr;
        for (auto& list : lists) {
            const SelectorSource* kept_here = nullptr; // the last of this statement that stays
            const SelectorSource* before_it = nullptr;
            for (auto& s : list) {
                // With what stood between them gone, `a b tag "x"` would read as `a tag "x"`: that
                // tag goes on in a statement of its own.
                const bool joins = kept_here && kept_here != before_it
                    && reads_as_its_tag(kept_here->selector, s.source->selector);
                if (!joins && kept < after.size() && s.source->selector == after[kept]) {
                    s.kept = true;
                    last = kept_here = s.source;
                    ++kept;
                }
                before_it = s.source;
            }
        }
        std::vector<std::string> added;
        if (kept < after.size()) {
            added = printer.selector_lists(
                { after.begin() + static_cast<std::ptrdiff_t>(kept), after.end() },
                view.names_from(), last ? &last->selector : nullptr);
        }
        if (lists.empty()) {
            out.added = std::move(added);
            return out;
        }
        // The first new ones go on after the last that stays, in the place of one that goes when
        // there is one, so that no two edits touch; with none that stays, in the last statement.
        const SelectorSource* instead = nullptr;
        if (!added.empty() && !added.front().empty()) {
            if (!last) {
                instead = lists.back().front().source;
            }
            for (std::size_t i = 0; last && i < lists.size(); ++i) {
                for (std::size_t j = 0; j + 1 < lists[i].size(); ++j) {
                    if (lists[i][j].source == last) {
                        instead = lists[i][j + 1].source;
                    }
                }
            }
            if (instead) {
                edits.push_back({ instead->span.from, instead->span.to, added.front() });
            } else {
                edits.push_back({ last->span.to, last->span.to, " " + added.front() });
            }
        }
        for (const auto& list : lists) {
            bool stays = false;
            for (const auto& s : list) {
                stays = stays || s.kept || s.source == instead;
            }
            stays = stays || holds_more(src, list);
            if (!stays) {
                edits.push_back(deletion(src, list.front().source->statement));
                continue;
            }
            out.last = list.front().source->statement;
            for (const auto& s : list) {
                if (!s.kept && s.source != instead) {
                    edits.push_back(clause_deletion(src, s.source->span));
                }
            }
        }
        if (!added.empty()) {
            out.added.assign(added.begin() + 1, added.end());
        }
        return out;
    }

    /// Whether statement `s` has its line, or lines, to itself but for a comment after it, so that
    /// another statement can go on the line below.
    bool alone_on_its_lines(std::string_view src, Span s)
    {
        const std::size_t ls = line_start(src, s.from);
        const std::size_t le = line_end(src, s.to);
        return le < src.size() && trim(src.substr(ls, s.from - ls)).empty()
            && blank_or_comment(src.substr(s.to, le - s.to));
    }

} // namespace

Plan plan_set_selectors(std::string_view src, const ParseResult& parsed, const op::SetSelectors& o)
{
    auto v = parsed.source_map.views.find(o.view);
    const View* view = parsed.model.views.find(o.view);
    if (v == parsed.source_map.views.end() || !view) {
        return std::nullopt;
    }
    const ViewSource& vs = v->second;
    // As Printer::view writes a view without one.
    const std::vector<Selector> everything { "*" };
    const auto& include = o.include.empty() && !view->scenario ? everything : o.include;
    std::vector<TextEdit> edits;
    const Printer printer(parsed.model);
    auto included = plan_list(src, printer, *view, vs, true, include, edits);
    auto excluded = plan_list(src, printer, *view, vs, false, o.exclude, edits);
    if (!included || !excluded) {
        return std::nullopt;
    }
    // New statements go on the line below the list they add to, a view's first `exclude` below its
    // `include`; else at the end of the view. Those for one place are one edit, `include` first.
    std::string below; // on the line at `below_at`
    std::uint32_t below_at = 0;
    std::string at_end;
    auto add = [&](const char* keyword, const ListPlan& list, const std::optional<Span>& last) {
        if (list.added.empty()) {
            return;
        }
        const bool fits = last && alone_on_its_lines(src, *last);
        const std::size_t ls = fits ? line_start(src, last->from) : 0;
        const std::string_view indent = fits ? src.substr(ls, last->from - ls) : "";
        std::string text;
        for (const auto& selectors : list.added) {
            text.append(indent).append(keyword).append(" ").append(selectors).append("\n");
        }
        if (!fits) {
            at_end += text;
            return;
        }
        const auto at = u32(line_end(src, last->to) + 1);
        if (!below.empty() && at != below_at) {
            edits.push_back({ below_at, below_at, std::exchange(below, { }) });
        }
        below_at = at;
        below += text;
    };
    add("include", *included, included->last);
    add("exclude", *excluded, excluded->last ? excluded->last : included->last);
    if (!below.empty()) {
        edits.push_back({ below_at, below_at, std::move(below) });
    }
    if (!at_end.empty()) {
        at_end.pop_back(); // its last line break
        append(edits, insert_into_body(src, vs.body, at_end));
    }
    // A new line where a statement goes takes its place: one edit, not two at the same offset.
    settle_edits(src, parsed.tree.comments, "", edits);
    return merge_edits(std::move(edits));
}

} // namespace dd::dsl::patching
