// The source patcher's plans for what a view is of, what it shows and how it is laid out: its head
// and its `include`, `exclude`, `layout` and `autonumber` statements.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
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

    /// The edits that make the `layout` statement of `view`, whose source is `vs`, say its layout.
    std::vector<TextEdit> layout_edits(std::string_view src, const ViewSource& vs, const View& view)
    {
        const std::string text = print_layout(view);
        // A layout that is all defaults is written as no `layout` at all: one that did not count
        // would, once the one that did is gone.
        if (text.empty()) {
            std::vector<TextEdit> edits;
            if (vs.layout) {
                edits.push_back(deletion(src, *vs.layout));
            }
            for (const Span& s : vs.spare_layouts) {
                edits.push_back(deletion(src, s));
            }
            return edits;
        }
        if (vs.layout) {
            return { { vs.layout->from, vs.layout->to, text } };
        }
        return insert_into_body(src, vs.body, text);
    }

    /// Where the spaces and tabs before `at` begin.
    std::uint32_t after_blanks(std::string_view src, std::uint32_t at)
    {
        while (at > 0 && (src[at - 1] == ' ' || src[at - 1] == '\t')) {
            --at;
        }
        return at;
    }

    /// The edits that make the head of a view say what it is of now: `target`, or nothing.
    std::vector<TextEdit> head_edits(std::string_view src, const ParseResult& parsed,
        const ViewSource& vs, const std::optional<ElementId>& target)
    {
        // What it is of is the one reference between its name and its body.
        for (const auto& ref : parsed.source_map.references) {
            const auto parts = parsed.source_map.parts(ref);
            if (parts.empty() || parts.front().from < vs.name.to
                || vs.body.from < parts.back().to) {
                continue;
            }
            const Span whole = ref.whole(parts);
            if (target) {
                return { { whole.from, whole.to, *target } };
            }
            // With the `of` before it, but not with a comment between the two.
            const Lexed lexed = lex_source(src.substr(vs.name.to, whole.from - vs.name.to));
            if (lexed.tokens.empty()) {
                break;
            }
            const Span of { vs.name.to + lexed.tokens.back().from,
                vs.name.to + lexed.tokens.back().to };
            if (lexed.comments.empty() || vs.name.to + lexed.comments.back().from < of.to) {
                return { clause_deletion(src, { of.from, whole.to }) };
            }
            return { { after_blanks(src, of.from), of.to, "" },
                { after_blanks(src, whole.from), whole.to, "" } };
        }
        return target ? std::vector<TextEdit> { { vs.name.to, vs.name.to, " of " + *target } }
                      : std::vector<TextEdit> { };
    }

    /// What `more` has besides all of `less`, in order; nothing when it does not have all of it.
    template <class T>
    std::optional<std::vector<const T*>> besides(
        const std::vector<T>& less, const std::vector<T>& more)
    {
        std::vector<const T*> out;
        auto next = less.begin();
        for (const T& value : more) {
            if (next != less.end() && value == *next) {
                ++next;
            } else {
                out.push_back(&value);
            }
        }
        return next == less.end() ? std::optional(std::move(out)) : std::nullopt;
    }

    /// Whether `now` is `then` with nothing but more. What the edit took out of `before` to make
    /// `then` is not more when it is still there: the text says it twice. `same` tells it.
    template <class T, class Same = std::equal_to<>>
    bool only_more(const std::vector<T>& now, const std::vector<T>& then,
        const std::vector<T>& before, const Same& same = { })
    {
        if (now == then) {
            return true;
        }
        const auto more = besides(then, now);
        auto in = [&](const std::vector<T>& items, const T& item) {
            return std::ranges::any_of(items, [&](const T& i) { return same(i, item); });
        };
        return more && std::ranges::none_of(*more, [&](const T* item) {
            return in(before, *item) && !in(then, *item);
        });
    }

    /// Whether `now` is `then`, which an edit made of `before`, with nothing but more selectors,
    /// hints, decorations or numbers. `included`: whether an `include` of the view found something
    /// before. One whose `include` found nothing showed everything, and shows what it finds now.
    bool view_only_adds(const View& now, const View& then, const View& before, bool included)
    {
        // A note that gets another name leaves its own to one that is named the same.
        const bool some_go = then.decorations.size() < before.decorations.size();
        auto same_name = [some_go](const Decoration& a, const Decoration& b) {
            return some_go && (a.name ? a.name == b.name : a == b);
        };
        if ((included && !only_more(now.include, then.include, before.include))
            || !only_more(now.exclude, then.exclude, before.exclude)
            || !only_more(now.hints, then.hints, before.hints)
            || !only_more(now.decorations, then.decorations, before.decorations, same_name)) {
            return false;
        }
        View rest = now;
        rest.include = then.include;
        rest.exclude = then.exclude;
        rest.hints = then.hints;
        rest.decorations = then.decorations;
        if (!then.autonumber) {
            rest.autonumber.reset();
        }
        return rest == then;
    }

    /// Whether the view's text has an `include`.
    bool includes(const ViewSource& source)
    {
        return std::ranges::any_of(source.selectors, &SelectorSource::include);
    }

} // namespace

const ViewId* view_that_can_grow(const Operation& op)
{
    if (const auto* of = std::get_if<op::SetViewOf>(&op)) {
        return &of->view;
    }
    if (const auto* added = std::get_if<op::AddDecoration>(&op)) {
        return &added->view;
    }
    if (const auto* replaced = std::get_if<op::ReplaceDecoration>(&op)) {
        return &replaced->view;
    }
    return nullptr;
}

bool only_adds_to_view(const Model& read, const Model& expected, std::string_view expected_text,
    const ViewId& id, const ParseResult& before)
{
    const View* now = read.views.find(id);
    const View* then = expected.views.find(id);
    const View* was = before.model.views.find(id);
    const auto source = before.source_map.views.find(id);
    if (!now || !then || !was || source == before.source_map.views.end()
        || !view_only_adds(*now, *then, *was, includes(source->second))) {
        return false;
    }
    Model without = read;
    without.views.set(id, *then);
    return print(without) == expected_text && same_attachments(read, expected)
        && !other_memberships(read, expected);
}

bool only_adds(const Model& read, const Model& expected, std::string_view expected_text,
    const ParseResult& before)
{
    // `read` without what it has more, which then says what `expected` does.
    Model without = read;
    const Model& was = before.model;
    // A line that could not have the name of an element or a scenario has it once that goes.
    auto named = [&](const std::string& id) {
        return was.elements.contains(id) || was.relationships.contains(id)
            || was.groups.contains(id) || was.scenarios.contains(id);
    };
    bool new_ones = true;
    auto keep = [&](auto& items, const auto& wanted, const auto& had) {
        items.erase_if([&](const auto& id, const auto&) {
            if (wanted.contains(id)) {
                return false;
            }
            new_ones = new_ones && !had(id);
            return true;
        });
    };
    keep(without.elements, expected.elements, named);
    keep(without.relationships, expected.relationships, named);
    keep(without.groups, expected.groups, named);
    keep(without.scenarios, expected.scenarios, named);
    keep(without.views, expected.views, [&](const auto& id) { return was.views.contains(id); });
    if (!new_ones) {
        return false;
    }
    // An `on`, an `in` or a step can name what was not there.
    for (const auto& then : expected.elements) {
        const Element* now = without.elements.find(then.id);
        if (now && !then.on && !then.on_relationship && (now->on || now->on_relationship)) {
            Element rest = *now;
            rest.on.reset();
            rest.on_relationship.reset();
            without.elements.set(then.id, std::move(rest));
        }
    }
    auto fewer_groups = [&](auto& items, const auto& wanted) {
        for (const auto& then : wanted) {
            const auto* now = items.find(then.id);
            if (now && now->member_of != then.member_of
                && besides(then.member_of, now->member_of)) {
                auto rest = *now;
                rest.member_of = then.member_of;
                items.set(then.id, std::move(rest));
            }
        }
    };
    fewer_groups(without.elements, expected.elements);
    fewer_groups(without.relationships, expected.relationships);
    for (const auto& then : expected.scenarios) {
        const Scenario* now = without.scenarios.find(then.id);
        if (now && now->steps != then.steps && besides(then.steps, now->steps)) {
            Scenario rest = *now;
            rest.steps = then.steps;
            without.scenarios.set(then.id, std::move(rest));
        }
    }
    for (const auto& then : expected.views) {
        const View* now = without.views.find(then.id);
        // A view the edit makes had nothing before.
        const View* had = was.views.find(then.id);
        const auto source = before.source_map.views.find(then.id);
        if (now && *now != then
            && view_only_adds(*now, then, had ? *had : View { },
                source == before.source_map.views.end() || includes(source->second))) {
            without.views.set(then.id, then);
        }
    }
    auto same_look = [](const StyleRule& a, const StyleRule& b) {
        return a.target == b.target && a.kind == b.kind && a.tag == b.tag;
    };
    if (only_more(without.styles.get(), expected.styles.get(), was.styles.get(), same_look)) {
        without.styles = expected.styles;
    }
    return print(without) == expected_text && same_attachments(without, expected)
        && !other_memberships(without, expected);
}

/// Rewrites only what of the `layout` statements reads differently.
Plan plan_set_layout(std::string_view src, const ParseResult& parsed, const op::SetLayout& o)
{
    auto v = parsed.source_map.views.find(o.view);
    const View* view = parsed.model.views.find(o.view);
    if (v == parsed.source_map.views.end() || !view) {
        return std::nullopt;
    }
    View changed = *view;
    changed.layout = o.layout;
    return merge_edits(layout_edits(src, v->second, changed));
}

Plan plan_set_view_of(std::string_view src, const ParseResult& parsed, const op::SetViewOf& o)
{
    auto v = parsed.source_map.views.find(o.view);
    const View* before = parsed.model.views.find(o.view);
    const auto applied = apply_operation(parsed.model, o);
    const View* after = applied ? applied->views.find(o.view) : nullptr;
    if (v == parsed.source_map.views.end() || !before || !after) {
        return std::nullopt;
    }
    if (*before == *after) {
        return std::vector<TextEdit> { };
    }
    const ViewSource& vs = v->second;
    std::vector<TextEdit> edits = head_edits(src, parsed, vs, o.scenario ? o.scenario : o.scope);
    const std::string_view scope = after->names_from();
    auto names = references_from(
        src, parsed, vs, *before, scope.empty() ? std::vector<std::string> { } : split_dots(scope));
    if (!names) {
        return std::nullopt;
    }
    append(edits, std::move(*names));
    if (before->layout != after->layout) {
        append(edits, layout_edits(src, vs, *after));
    }
    // What a view without `include` shows is said by its `of`, so only `*` that goes is an edit.
    if (after->include.empty()
        && !plan_list(src, Printer(parsed.model), *before, vs, true, after->include, edits)) {
        return std::nullopt;
    }
    // It would say nothing in a view that is not a scenario's. One that said nothing before is the
    // text's own, and counts from now on when the view becomes a scenario's.
    if (before->scenario && !after->scenario) {
        for (const Span& s : vs.autonumber) {
            edits.push_back(deletion(src, s));
        }
    }
    return merge_edits(std::move(edits));
}

/// Adds `autonumber`, or removes each one there is.
Plan plan_set_autonumber(
    std::string_view src, const ParseResult& parsed, const op::SetAutonumber& o)
{
    auto v = parsed.source_map.views.find(o.view);
    if (v == parsed.source_map.views.end()) {
        return std::nullopt;
    }
    const std::vector<Span>& written = v->second.autonumber;
    if (o.autonumber) {
        return written.empty() ? insert_into_body(src, v->second.body, "autonumber")
                               : std::vector<TextEdit> { };
    }
    std::vector<TextEdit> edits;
    for (const Span& s : written) {
        edits.push_back(deletion(src, s));
    }
    return merge_edits(std::move(edits));
}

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
