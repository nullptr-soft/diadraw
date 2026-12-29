// The source patcher's plans for elements: removing one (with what it cascades to) and updating its
// clauses.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/views.hpp"

namespace dd::dsl::patching {

namespace {

    /// The declaration of a new element.
    std::string element_text(const Element& element, const Model& model)
    {
        return Printer(model).element_head(element);
    }

} // namespace

Plan plan_add_element(std::string_view src, const ParseResult& parsed, const Element& element)
{
    const auto& map = parsed.source_map;
    if (element.parent && element.id != *element.parent + "." + local_name(element)) {
        return std::nullopt;
    }
    if (!element.parent && element.id.find('.') != std::string::npos) {
        return std::nullopt;
    }
    // A reference the new element's name would hide is written again so it still reaches what it
    // names (`.db` inside a `shop` that gets a `db`).
    std::vector<TextEdit> edits;
    if (const std::string local = local_name(element); writes_word(src, map, local)) {
        auto after = apply_operation(parsed.model, op::AddElement { element });
        if (!after) {
            return std::nullopt;
        }
        auto hidden = hidden_references(src, parsed, after->model, local);
        if (!hidden) {
            return std::nullopt;
        }
        edits = std::move(*hidden);
    }
    auto with = [&](std::vector<TextEdit> insertion) -> Plan {
        append(edits, std::move(insertion));
        return merge_edits(std::move(edits));
    };
    std::string text = element_text(element, parsed.model);
    if (element.group) {
        auto g = map.groups.find(*element.group);
        if (g == map.groups.end()) {
            return std::nullopt;
        }
        return with(insert_into_body(src, g->second.body, text));
    }
    if (element.parent) {
        auto p = map.elements.find(*element.parent);
        if (p == map.elements.end()) {
            return std::nullopt;
        }
        const auto& parent = p->second;
        if (parent.body) {
            return with(insert_into_body(src, *parent.body, text));
        }
        std::string indent = indent_of(src, parent.decl.from);
        auto lines = split_lines(text);
        for (auto& l : lines) {
            if (!l.empty()) {
                l = indent + std::string(kBodyIndent) + l;
            }
        }
        return with({ { parent.decl.to, parent.decl.to,
            " {\n" + join(lines, "\n") + "\n" + indent + "}" } });
    }
    return with(insert_top_level(src, parsed, text));
}

namespace {

    bool hint_names_any(const LayoutHint& hint, const std::vector<ElementId>& ids)
    {
        auto in = [&](const std::string& id) {
            return std::find(ids.begin(), ids.end(), id) != ids.end();
        };
        if (const auto* h = std::get_if<PinHint>(&hint)) {
            return in(h->element) || in(h->reference);
        }
        if (const auto* h = std::get_if<PinAtHint>(&hint)) {
            return in(h->element);
        }
        if (const auto* h = std::get_if<SizeHint>(&hint)) {
            return in(h->element);
        }
        if (const auto* h = std::get_if<RotateHint>(&hint)) {
            return in(h->element);
        }
        if (const auto* h = std::get_if<DirectionHint>(&hint)) {
            return in(h->element);
        }
        if (const auto* h = std::get_if<AlignHint>(&hint)) {
            return std::any_of(h->elements.begin(), h->elements.end(), in);
        }
        if (const auto* h = std::get_if<OrderHint>(&hint)) {
            return std::any_of(h->elements.begin(), h->elements.end(), in);
        }
        return false;
    }

} // namespace

std::vector<Span> rules_naming(const ParseResult& parsed, const std::vector<std::string>& ids)
{
    std::vector<Span> out;
    const auto& rules = parsed.model.styles;
    for (std::size_t i = 0; i < rules.size() && i < parsed.source_map.styles.size(); ++i) {
        const auto& kind = rules[i].kind;
        if (rules[i].imported_from) {
            continue; // another file's block: that file keeps it
        }
        if (rules[i].names_by_id() && std::find(ids.begin(), ids.end(), *kind) != ids.end()
            && !parsed.model.kind_in_use(*kind)) {
            out.push_back(parsed.source_map.styles[i].decl);
        }
    }
    return out;
}

namespace {

    /// Whether a line ends on one of the lines `ids`, or an element is attached to one.
    bool touches_lines_on(const Model& model, const std::set<std::string, std::less<>>& ids)
    {
        return model.named_by([&](std::string_view id) { return ids.contains(id); }).has_value();
    }

} // namespace

bool puts_on_a_line(const Operation& op)
{
    return std::visit(
        [](const auto& o) {
            using T = std::decay_t<decltype(o)>;
            auto on_line = [](const Relationship& r) {
                return r.source.relationship || r.target.relationship;
            };
            if constexpr (std::is_same_v<T, op::Batch>) {
                return std::any_of(o.operations.begin(), o.operations.end(), puts_on_a_line);
            } else if constexpr (std::is_same_v<T, op::AddRelationship>) {
                return on_line(o.relationship);
            } else if constexpr (std::is_same_v<T, op::UpdateRelationship>) {
                return on_line(o.relationship);
            } else if constexpr (std::is_same_v<T, op::ReconnectRelationship>) {
                return o.source.relationship.has_value() || o.target.relationship.has_value();
            } else if constexpr (std::is_same_v<T, op::AddElement>
                || std::is_same_v<T, op::UpdateElement>) {
                return o.element.on_relationship.has_value();
            } else {
                return false;
            }
        },
        static_cast<const Operation::variant&>(op));
}

bool same_attachments(const Model& a, const Model& b)
{
    if (a.elements.size() != b.elements.size()) {
        return false;
    }
    for (const auto& e : b.elements) {
        const Element* other = a.elements.find(e.id);
        if (!other || other->on != e.on || other->on_relationship != e.on_relationship) {
            return false;
        }
    }
    return true;
}

std::optional<std::string> other_attachments(const Model& a, const Model& b)
{
    for (const auto& e : b.elements) {
        const Element* other = a.elements.find(e.id);
        if (other && other->on == e.on && other->on_relationship == e.on_relationship) {
            continue;
        }
        if (other && e.on && other->on) {
            return quote(*e.on) + " in the `on` of " + quote(e.id) + " would read as "
                + quote(*other->on) + " where it is written, so rename it or what takes its name";
        }
        return "what " + quote(e.id) + " is on would read back differently";
    }
    return std::nullopt;
}

std::optional<std::string> other_memberships(const Model& a, const Model& b)
{
    for (const auto& e : b.elements) {
        const Element* other = a.elements.find(e.id);
        if (other && other->member_of == e.member_of) {
            continue;
        }
        if (other && other->member_of.size() == e.member_of.size()) {
            const auto [want, got] = std::ranges::mismatch(e.member_of, other->member_of);
            return quote(*want) + " in the `in` of " + quote(e.id) + " would read as " + quote(*got)
                + " where it is written";
        }
        return "the groups of " + quote(e.id) + " would read back differently";
    }
    return std::nullopt;
}

std::optional<std::vector<Operation>> cascade_steps(const Model& model, const Operation& op)
{
    if (!std::holds_alternative<op::RemoveRelationship>(op)
        && !std::holds_alternative<op::RemoveElement>(op)) {
        return std::nullopt;
    }
    // Most models have no line on a line and nothing on one: one pass, no allocation.
    if (!model.named_by([](std::string_view) { return true; })) {
        return std::nullopt;
    }
    std::set<std::string, std::less<>> lines; // the lines the removal takes
    std::set<std::string, std::less<>> removed; // the elements it takes
    if (const auto* o = std::get_if<op::RemoveRelationship>(&op)) {
        lines.insert(o->id);
    } else if (const auto* e = std::get_if<op::RemoveElement>(&op)) {
        for (auto& id : model.removed_with(e->id)) {
            removed.insert(std::move(id));
        }
        for (const auto& r : model.relationships) {
            if (removed.contains(r.source.element) || removed.contains(r.target.element)) {
                lines.insert(r.id);
            }
        }
    } else {
        return std::nullopt;
    }
    if (lines.empty() || !touches_lines_on(model, lines)) {
        return std::nullopt;
    }
    std::vector<RelationshipId> on = model.lines_on(lines);
    lines.insert(on.begin(), on.end());
    std::vector<Operation> steps;
    for (const auto& e : model.elements) {
        if (e.on_relationship && lines.contains(*e.on_relationship) && !removed.contains(e.id)) {
            Element bare = e;
            bare.on_relationship.reset();
            steps.emplace_back(op::UpdateElement { std::move(bare) });
        }
    }
    // The lines on lines, each before the lines it ends on.
    const std::set<std::string, std::less<>> on_set(on.begin(), on.end());
    const auto order = model.ends_first([&](std::string_view id) { return on_set.contains(id); });
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        steps.emplace_back(op::RemoveRelationship { (*it)->id });
    }
    steps.push_back(op);
    return steps;
}

Plan plan_remove_element(std::string_view src, const ParseResult& parsed, const ElementId& id)
{
    const auto& model = parsed.model;
    const auto& map = parsed.source_map;
    auto ids = model.removed_with(id);
    const std::set<std::string_view, std::less<>> removed(ids.begin(), ids.end());
    auto has = [&](std::string_view x) { return removed.contains(x); };
    std::vector<Span> spans;
    std::vector<std::string> gone;
    auto decl = map.elements.find(id);
    if (decl == map.elements.end()) {
        return std::nullopt;
    }
    spans.push_back(decl->second.decl);
    // An element attached to a removed one (`on`) goes too, with its body, where it is declared.
    for (const auto& other : ids) {
        const Element* e = model.elements.find(other);
        if (other == id || !e || (e->parent && has(*e->parent))) {
            continue;
        }
        auto other_decl = map.elements.find(other);
        if (other_decl == map.elements.end()) {
            return std::nullopt;
        }
        spans.push_back(other_decl->second.decl);
    }
    for (const auto& r : model.relationships) {
        if (has(r.source.element) || has(r.target.element)) {
            auto source = map.relationships.find(r.id);
            if (source == map.relationships.end()) {
                return std::nullopt;
            }
            spans.push_back(source->second.decl);
            gone.push_back(r.id);
        }
    }
    // What is `in` a removed element and stays is not patched: the whole document is printed again.
    auto in_removed = [&](const std::vector<ElementId>& groups) {
        return std::any_of(groups.begin(), groups.end(), [&](const auto& g) { return has(g); });
    };
    for (const auto& e : model.elements) {
        if (!has(e.id) && in_removed(e.member_of)) {
            return std::nullopt;
        }
    }
    for (const auto& r : model.relationships) {
        if (!has(r.source.element) && !has(r.target.element) && in_removed(r.member_of)) {
            return std::nullopt;
        }
    }
    // A line on a removed line goes too, and what hangs from one stays, unattached: the whole
    // document is printed again.
    if (!gone.empty() && touches_lines_on(model, { gone.begin(), gone.end() })) {
        return std::nullopt;
    }
    // A scenario declared in a removed element goes with its declaration. Steps in the others that
    // name a removed element are not patched: the whole document is printed again.
    auto declared_in_removed = [&](const ElementId& s) {
        auto dot = s.rfind('.');
        return dot != std::string::npos && has(s.substr(0, dot));
    };
    for (const auto& s : model.scenarios) {
        if (declared_in_removed(s.id)) {
            continue;
        }
        for (const auto& p : sequence_participants(s.steps)) {
            if (has(p)) {
                return std::nullopt;
            }
        }
    }
    std::vector<TextEdit> edits;
    for (const auto& view : model.views) {
        auto vs_it = map.views.find(view.id);
        if (vs_it == map.views.end()) {
            return std::nullopt;
        }
        const auto& vs = vs_it->second;
        if ((view.scope && has(*view.scope))
            || (view.scenario && declared_in_removed(*view.scenario))) {
            spans.push_back(vs.decl);
            continue;
        }
        for (std::size_t i = 0; i < view.hints.size() && i < vs.hints.size(); ++i) {
            const auto& hint = view.hints[i];
            if (const RelationshipId* line = hint_line(hint)) {
                if (std::find(gone.begin(), gone.end(), *line) != gone.end()) {
                    spans.push_back(vs.hints[i]);
                }
                continue;
            }
            if (hint_names_any(hint, ids)) {
                spans.push_back(vs.hints[i]);
            }
        }
        // Notes and boxes attached to a removed element go with it, and so do the arrows that
        // end at it or at one of them.
        const auto going = decorations_going(
            view,
            [&](std::size_t, const Decoration& d) {
                return (d.reference && has(*d.reference))
                    || std::any_of(
                        d.around.begin(), d.around.end(), [&](const auto& e) { return has(e); });
            },
            has);
        for (std::size_t i : going) {
            if (i < vs.decorations.size()) {
                spans.push_back(vs.decorations[i]);
            }
        }
        // Selectors: drop the token, or the whole statement when it was the last one.
        std::vector<std::pair<std::uint32_t, std::vector<const SelectorSource*>>> statements;
        for (const auto& sel : vs.selectors) {
            auto it = std::find_if(statements.begin(), statements.end(),
                [&](const auto& s) { return s.first == sel.statement.from; });
            if (it == statements.end()) {
                statements.push_back({ sel.statement.from, { &sel } });
            } else {
                it->second.push_back(&sel);
            }
        }
        for (const auto& [_, sels] : statements) {
            std::vector<const SelectorSource*> doomed;
            for (const auto* s : sels) {
                if (has(s->selector)) {
                    doomed.push_back(s);
                }
            }
            if (doomed.empty()) {
                continue;
            }
            if (doomed.size() == sels.size()) {
                // `include x` with x gone would turn into "include everything"; that needs a
                // reprint.
                if (sels[0]->include) {
                    return std::nullopt;
                }
                spans.push_back(sels[0]->statement);
            } else {
                for (const auto* s : doomed) {
                    edits.push_back(deletion(src, s->span));
                }
            }
        }
    }
    // Style blocks that name a removed element or line go with it, as the operation removes them.
    std::vector<std::string> named = ids;
    // A line's name that an element left in place has too names that element: its block stays.
    for (const auto& rid : gone) {
        if (!model.elements.contains(rid) || has(rid)) {
            named.push_back(rid);
        }
    }
    for (const Span& block : rules_naming(parsed, named)) {
        spans.push_back(block);
    }
    std::vector<TextEdit> all;
    for (const auto& s : spans) {
        all.push_back(deletion(src, s));
    }
    for (auto& e : edits) {
        all.push_back(std::move(e));
    }
    return merge_edits(std::move(all));
}

Plan plan_update_element(std::string_view src, const ParseResult& parsed, const Element& after)
{
    auto found = parsed.source_map.elements.find(after.id);
    const Element* before = parsed.model.elements.find(after.id);
    if (found == parsed.source_map.elements.end() || !before) {
        return std::nullopt;
    }
    const ElementSource& es = found->second;
    std::vector<TextEdit> edits;
    std::string appended;

    // Kind and name. A new label goes right after the kind, in the same edit.
    std::string kind_text = after.kind != before->kind ? after.kind : std::string();
    if (after.name != before->name && es.label) {
        edits.push_back({ es.label->from, es.label->to, quote(after.name) });
    } else if (after.name != before->name) {
        if (kind_text.empty()) {
            kind_text = before->kind;
        }
        kind_text += " " + quote(after.name);
    }
    if (!kind_text.empty()) {
        std::string_view written = src.substr(es.kind.from, es.kind.to - es.kind.from);
        if (kind_text != written) {
            edits.push_back({ es.kind.from, es.kind.to, kind_text });
        }
    }

    std::string appended_members;
    clause_edits(src, es.clauses, clause_values(*before, parsed.model),
        clause_values(after, parsed.model), edits, appended, indent_of(src, es.kind.from),
        &appended_members);

    // New clauses go after the head's last clause, and new members after the last member that
    // stays, as the printer writes them: members one to a line under the head.
    std::uint32_t head_end = es.label ? std::max(es.kind.to, es.label->to) : es.kind.to;
    std::uint32_t members_end = head_end;
    for (const auto& c : es.clauses) {
        bool member = c.kind == ClauseSource::Kind::Member;
        if (removed_by(src, edits, c.span)) {
            continue;
        }
        (member ? members_end : head_end) = std::max(member ? members_end : head_end, c.span.to);
    }
    members_end = std::max(members_end, head_end);
    // A comment that ends the line, right after the last member, stays on it: a new member line
    // goes after it.
    std::size_t le = line_end(src, members_end);
    if (le > members_end && src[le - 1] == '\r') {
        --le;
    }
    if (const Comment* c = comment_ending_line(parsed.tree.comments, le); c
        && c->from >= members_end && trim(src.substr(members_end, c->from - members_end)).empty()) {
        members_end = u32(le);
    }
    if (members_end == head_end) {
        appended += appended_members;
        appended_members.clear();
    }
    if (!appended.empty()) {
        edits.push_back({ head_end, head_end, appended });
    }
    if (!appended_members.empty()) {
        edits.push_back({ members_end, members_end, appended_members });
    }
    settle_edits(src, parsed.tree.comments, indent_of(src, es.kind.from), edits);
    return merge_edits(std::move(edits));
}

Plan plan_describe_model(
    std::string_view src, const ParseResult& parsed, const op::DescribeModel& o)
{
    const auto& map = parsed.source_map;
    if (!map.model_head || map.model_heads > 1) {
        return std::nullopt;
    }
    const ModelSource& ms = *map.model_head;
    const Model& before = parsed.model;
    std::vector<TextEdit> edits;
    // The title goes right after `model`, before any description.
    std::string title;
    if (o.title != before.title) {
        if (ms.label && o.title) {
            edits.push_back({ ms.label->from, ms.label->to, quote(*o.title) });
        } else if (ms.label) {
            edits.push_back(clause_deletion(src, *ms.label));
        } else {
            title = " " + quote(*o.title);
        }
    }
    ClauseValues was;
    was.description = before.description;
    ClauseValues now;
    now.description = o.description;
    std::string appended;
    const std::string indent = indent_of(src, ms.keyword.from);
    clause_edits(src, ms.clauses, was, now, edits, appended, indent);
    std::uint32_t head_end = ms.label ? ms.label->to : ms.keyword.to;
    for (const auto& c : ms.clauses) {
        if (!removed_by(src, edits, c.span)) {
            head_end = std::max(head_end, c.span.to);
        }
    }
    if (!title.empty() && head_end == ms.keyword.to) {
        appended = title + appended;
    } else if (!title.empty()) {
        edits.push_back({ ms.keyword.to, ms.keyword.to, title });
    }
    if (!appended.empty()) {
        edits.push_back({ head_end, head_end, appended });
    }
    settle_edits(src, parsed.tree.comments, indent, edits);
    return merge_edits(std::move(edits));
}

} // namespace dd::dsl::patching
