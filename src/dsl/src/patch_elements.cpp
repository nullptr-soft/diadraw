// The source patcher's plans for elements: removing one (with what it cascades to) and updating its
// clauses.

#include "error_lines.hpp"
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
        auto hidden = hidden_references(src, parsed, *after, local);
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

    /// Whether `hint` names an element that is `in`.
    template <class In> bool hint_names_any(const LayoutHint& hint, const In& in)
    {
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
        if (const auto* h = std::get_if<PinEndHint>(&hint)) {
            return std::any_of(h->elements.begin(), h->elements.end(), in);
        }
        return false;
    }

} // namespace

std::vector<Span> rules_naming(
    const ParseResult& parsed, const std::set<std::string, std::less<>>& ids)
{
    std::vector<Span> out;
    const auto& rules = parsed.model.styles;
    for (std::size_t i = 0; i < rules.size() && i < parsed.source_map.styles.size(); ++i) {
        const auto& kind = rules[i].kind;
        if (rules[i].imported_from) {
            continue; // another file's block: that file keeps it
        }
        if (rules[i].names_by_id() && ids.contains(*kind) && !parsed.model.kind_in_use(*kind)) {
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

bool removes(const Operation& op)
{
    return std::holds_alternative<op::RemoveRelationship>(op)
        || std::holds_alternative<op::RemoveElement>(op);
}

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
    if (!removes(op)) {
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

namespace {

    /// The steps in each section of a frame, or in a coregion; none for another step.
    std::vector<const std::vector<SequenceItem>*> sections_of(const SequenceItem& step)
    {
        std::vector<const std::vector<SequenceItem>*> out;
        if (const auto* frame = std::get_if<SequenceFrame>(&step)) {
            for (const FrameSection& section : frame->sections) {
                out.push_back(&section.items);
            }
        } else if (const auto* coregion = std::get_if<SequenceCoregion>(&step)) {
            out.push_back(&coregion->items);
        }
        return out;
    }

    /// Whether both are a frame of one kind with the same sections, or a coregion on one lifeline,
    /// whatever steps they hold.
    bool same_block(const SequenceItem& a, const SequenceItem& b)
    {
        if (const auto* frame = std::get_if<SequenceFrame>(&a)) {
            const auto* other = std::get_if<SequenceFrame>(&b);
            return other && frame->frame == other->frame
                && std::ranges::equal(frame->sections, other->sections, { }, &FrameSection::label,
                    &FrameSection::label);
        }
        const auto* coregion = std::get_if<SequenceCoregion>(&a);
        const auto* other = std::get_if<SequenceCoregion>(&b);
        return coregion && other && coregion->element == other->element;
    }

    /// Adds to `spans` where the steps of `before` that `after` has no more are written, those in a
    /// frame or a coregion that stays too. False when `after` has steps that `before` has not.
    bool steps_gone(const std::vector<StepSource>& written, const std::vector<SequenceItem>& before,
        const std::vector<SequenceItem>& after, std::vector<Span>& spans)
    {
        if (written.size() != before.size() || after.size() > before.size()) {
            return false;
        }
        auto kept = after.begin();
        for (std::size_t i = 0; i < before.size(); ++i) {
            if (kept != after.end() && before[i] == *kept) {
                ++kept;
                continue;
            }
            if (kept != after.end() && same_block(before[i], *kept)) {
                const auto was = sections_of(before[i]);
                const auto now = sections_of(*kept);
                const std::size_t others = spans.size();
                bool fewer = true;
                for (std::size_t s = 0; s < was.size() && fewer; ++s) {
                    fewer = steps_gone(written[i].sections[s], *was[s], *now[s], spans);
                }
                if (fewer) {
                    ++kept;
                    continue;
                }
                spans.resize(others);
            }
            spans.push_back(written[i].decl);
        }
        return kept == after.end();
    }

    /// Deletes the steps that `after` has no more, when nothing else of the scenario changes: the
    /// other lines and all comments but theirs stay as they are.
    Plan plan_drop_steps(std::string_view src, const ParseResult& parsed, const Scenario& after)
    {
        const auto source = parsed.source_map.scenarios.find(after.id);
        const Scenario* before = parsed.model.scenarios.find(after.id);
        std::vector<Span> spans;
        if (source == parsed.source_map.scenarios.end() || !before || before->name != after.name
            || !steps_gone(source->second.steps, before->steps, after.steps, spans)) {
            return std::nullopt;
        }
        std::vector<TextEdit> edits;
        edits.reserve(spans.size());
        for (const Span& span : spans) {
            edits.push_back(deletion(src, span));
        }
        return merge_edits(std::move(edits));
    }

    /// Writes the scenario's title, when nothing else of it changes: after the word `scenario`, or
    /// nothing there when the title is the scenario's own name.
    Plan plan_title(std::string_view src, const ParseResult& parsed, const Scenario& after)
    {
        const auto source = parsed.source_map.scenarios.find(after.id);
        const Scenario* before = parsed.model.scenarios.find(after.id);
        if (source == parsed.source_map.scenarios.end() || !before || before->name == after.name
            || before->steps != after.steps) {
            return std::nullopt;
        }
        const ScenarioSource& at = source->second;
        const std::string_view name = src.substr(at.name.from, at.name.to - at.name.from);
        const std::string title = after.name == name ? std::string() : quote(after.name);
        if (!at.label) {
            return std::vector<TextEdit> { { at.keyword.to, at.keyword.to, " " + title } };
        }
        // Without a title, the space in front of it goes too.
        std::uint32_t from = at.label->from;
        while (title.empty() && from > at.keyword.to
            && (src[from - 1] == ' ' || src[from - 1] == '\t')) {
            --from;
        }
        return std::vector<TextEdit> { { from, at.label->to, title } };
    }

} // namespace

Plan plan_replace_scenario(std::string_view src, const ParseResult& parsed, const Scenario& after)
{
    if (auto edits = plan_title(src, parsed, after)) {
        return edits;
    }
    if (auto edits = plan_drop_steps(src, parsed, after)) {
        return edits;
    }
    const auto s = parsed.source_map.scenarios.find(after.id);
    if (s == parsed.source_map.scenarios.end()) {
        return std::nullopt;
    }
    const Span& decl = s->second.decl;
    if (parsed.tree.nested_too_deep || error_in(src, parsed, decl)) {
        return std::nullopt;
    }
    // Printed flush left, then each further line at the declaration's own indent.
    const std::string indent = indent_of(src, decl.from);
    auto lines = split_lines(Printer(parsed.model).scenario(after, 0));
    for (std::size_t i = 1; i < lines.size(); ++i) {
        if (!lines[i].empty()) {
            lines[i] = indent + lines[i];
        }
    }
    return std::vector<TextEdit> { { decl.from, decl.to, join(lines, "\n") } };
}

Plan plan_remove_elements(
    std::string_view src, const ParseResult& parsed, const std::vector<ElementId>& picked)
{
    const auto& model = parsed.model;
    const auto& map = parsed.source_map;
    std::set<std::string, std::less<>> removed;
    for (const ElementId& id : picked) {
        for (auto& with : model.removed_with(id)) {
            removed.insert(std::move(with));
        }
    }
    auto has = [&](std::string_view x) { return removed.contains(x); };
    std::vector<Span> spans;
    std::set<std::string, std::less<>> gone; // the lines that go too
    // Each with its body, and what is attached to it (`on`) where that is declared.
    for (const auto& id : removed) {
        const Element* e = model.elements.find(id);
        if (e && e->parent && has(*e->parent)) {
            continue;
        }
        auto decl = map.elements.find(id);
        if (decl == map.elements.end()) {
            return std::nullopt;
        }
        spans.push_back(decl->second.decl);
    }
    for (const auto& r : model.relationships) {
        if (has(r.source.element) || has(r.target.element)) {
            auto source = map.relationships.find(r.id);
            if (source == map.relationships.end()) {
                return std::nullopt;
            }
            spans.push_back(source->second.decl);
            gone.insert(r.id);
        }
    }
    std::vector<TextEdit> edits;
    // The model without them, worked out when what stays names one of them.
    std::optional<Model> after;
    auto without = [&]() -> const Model& {
        if (!after) {
            op::Batch all;
            for (const ElementId& id : picked) {
                all.operations.emplace_back(op::RemoveElement { id });
            }
            auto applied = apply_operation(model, all);
            if (applied) {
                after = std::move(*applied);
            } else {
                after = model;
            }
        }
        return *after;
    };
    // What is `in` a removed element, or has it as a fact's value, and stays loses that name.
    auto names_removed = [&](const auto& stays) {
        return std::ranges::any_of(stays.member_of, has)
            || std::ranges::any_of(stays.facts, [&](const Fact& f) {
                   return f.value_kind == FactValueKind::Element
                       && std::ranges::any_of(f.values, has);
               });
    };
    for (const auto& e : model.elements) {
        if (has(e.id) || !names_removed(e)) {
            continue;
        }
        const Element* now = without().elements.find(e.id);
        auto edited = now ? plan_update_element(src, parsed, *now) : std::nullopt;
        if (!edited) {
            return std::nullopt;
        }
        append(edits, std::move(*edited));
    }
    for (const auto& r : model.relationships) {
        if (has(r.source.element) || has(r.target.element) || !names_removed(r)) {
            continue;
        }
        const Relationship* now = without().relationships.find(r.id);
        auto edited = now ? plan_update_relationship(src, parsed, *now) : std::nullopt;
        if (!edited) {
            return std::nullopt;
        }
        append(edits, std::move(*edited));
    }
    // A line on a removed line goes too, and what hangs from one stays, unattached: the whole
    // document is printed again.
    if (!gone.empty() && touches_lines_on(model, gone)) {
        return std::nullopt;
    }
    // A scenario declared in a removed element goes with its declaration. The others lose the
    // steps that name a removed element.
    auto declared_in_removed = [&](const ElementId& s) {
        auto dot = s.rfind('.');
        return dot != std::string::npos && has(s.substr(0, dot));
    };
    for (const auto& s : model.scenarios) {
        if (declared_in_removed(s.id)) {
            continue;
        }
        if (std::ranges::any_of(sequence_participants(s.steps), has)) {
            const Scenario* now = without().scenarios.find(s.id);
            auto edited = now ? plan_drop_steps(src, parsed, *now) : std::nullopt;
            if (!edited) {
                return std::nullopt;
            }
            append(edits, std::move(*edited));
        }
    }
    const std::vector<ErrorAt> errors = errors_of(src, parsed);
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
                if (gone.contains(*line)) {
                    spans.push_back(vs.hints[i]);
                }
                continue;
            }
            if (hint_names_any(hint, has)) {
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
        // `include x` with x gone would turn into "include everything", which the view then says.
        // One with an error, in it or on the rest of its line, stays, without x. One that is cut
        // short after x (`include x.`), as the parser says on the next line, goes with it.
        auto wrong = [&](const SelectorSource& s) {
            const std::size_t end = line_end(src, s.statement.to);
            auto place = [](const ErrorAt& e) { return *e.at; };
            const auto from = std::ranges::lower_bound(errors, s.statement.from, { }, place);
            return std::any_of(from, std::ranges::lower_bound(errors, end, { }, place),
                [&](const ErrorAt& e) { return e.error->span.from < end; });
        };
        bool everything
            = !view.scenario && std::ranges::none_of(vs.selectors, [&](const SelectorSource& s) {
                  return s.include && (!has(s.selector) || wrong(s));
              });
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
            if (everything && sels[0]->include) {
                everything = false; // once
                edits.push_back({ doomed[0]->span.from, doomed[0]->span.to, "*" });
                doomed.erase(doomed.begin());
            } else if (doomed.size() == sels.size() && !wrong(*sels[0])) {
                spans.push_back(sels[0]->statement);
                continue;
            }
            for (const auto* s : doomed) {
                edits.push_back(deletion(src, s->span));
            }
        }
    }
    // Style blocks that name a removed element or line go with it, as the operation removes them.
    // A line's name that an element left in place has too names that element: its block stays.
    auto named = removed;
    for (const auto& rid : gone) {
        if (!model.elements.contains(rid)) {
            named.insert(rid);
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
