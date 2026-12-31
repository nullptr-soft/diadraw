// The lowering of a text (lowering.hpp), phase by phase. Sequence views: a scenario's steps as the
// items and messages of a sequence view.

#include "lowering.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dd::dsl::lowering {

std::vector<SequenceItem> Lowering::sequence_items(
    const Node& body, const std::vector<std::string>& scope, std::vector<StepSource>& written)
{
    std::vector<SequenceItem> items;
    auto refs = [&](const Node& n) -> std::optional<std::vector<ElementId>> {
        std::vector<ElementId> ids;
        for (const Node* q : n.all(NodeType::QualifiedName)) {
            auto id = resolve_element(*q, scope);
            if (!id) {
                return std::nullopt;
            }
            ids.push_back(*id);
        }
        return ids;
    };
    auto label = [&](const Node& n) -> std::optional<std::string> {
        const Node* l = n.child(NodeType::Label);
        if (!l) {
            return std::nullopt;
        }
        return unquote(text(*l));
    };
    // A step on participants: none destroyed above. They take part from here.
    auto on_lifelines = [&](const Node& item, const std::vector<ElementId>& ids) {
        for (const auto& id : ids) {
            if (destroyed_.contains(id)) {
                report(Severity::Error, span(item), destroyed_message(id));
                return false;
            }
        }
        seen_.insert(ids.begin(), ids.end());
        return true;
    };
    for (const auto& item : body.children) {
        std::vector<std::vector<StepSource>> sections; // of a frame or a coregion
        std::optional<Span> head; // of a frame
        switch (item.type) {
        case NodeType::Message: {
            if (auto m = message(item, scope)) {
                items.emplace_back(std::move(*m));
            } else if (const Node* name = item.child(NodeType::Name)) {
                refused_names_.emplace(text(*name));
            }
            break;
        }
        case NodeType::Destroy: {
            auto ids = refs(item);
            if (!ids || ids->empty()) {
                break;
            }
            const ElementId& id = (*ids)[0];
            if (!destroyed_.insert(id).second) {
                report(Severity::Error, span(item),
                    "\"" + id + "\" is destroyed above already; remove this destroy");
                break;
            }
            seen_.insert(id);
            items.emplace_back(SequenceDestroy { id });
            break;
        }
        case NodeType::Coregion: {
            auto ids = refs(item);
            const Node* inner = item.child(NodeType::SeqBody);
            if (!ids || ids->empty() || !inner || !on_lifelines(item, *ids)) {
                break;
            }
            // The steps in it are on its lifeline: message() checks each against it.
            std::optional<ElementId> outer = std::exchange(coregion_on_, (*ids)[0]);
            std::vector<SequenceItem> steps
                = sequence_items(*inner, scope, sections.emplace_back());
            coregion_on_ = std::move(outer);
            items.emplace_back(SequenceCoregion { (*ids)[0], std::move(steps) });
            break;
        }
        case NodeType::Continuation: {
            auto ids = refs(item);
            if (ids && !ids->empty() && on_lifelines(item, *ids)) {
                items.emplace_back(SequenceContinuation { *ids, label(item).value_or("") });
            }
            break;
        }
        case NodeType::Invariant: {
            auto ids = refs(item);
            if (!ids || ids->empty()) {
                break;
            }
            if (ids->size() > 1) {
                report(Severity::Error, span(item),
                    "A state invariant is on one lifeline: write invariant "
                        + std::string(text(*item.child(NodeType::Label))) + " over " + (*ids)[0]);
                break;
            }
            if (on_lifelines(item, *ids)) {
                items.emplace_back(SequenceInvariant { (*ids)[0], label(item).value_or("") });
            }
            break;
        }
        case NodeType::TimeConstraint: {
            auto names = step_names(item);
            if (names.size() == 1) {
                items.emplace_back(SequenceTime { label(item).value_or(""), names[0] });
            }
            break;
        }
        case NodeType::DurationConstraint: {
            auto names = step_names(item);
            if (names.size() == 2) {
                items.emplace_back(
                    SequenceDuration { label(item).value_or(""), names[0], names[1] });
            }
            break;
        }
        case NodeType::GeneralOrder: {
            auto names = step_names(item);
            if (names.size() == 2 && names[0] == names[1]) {
                report(Severity::Error, span(item),
                    "A message cannot come before itself: name two messages");
            } else if (names.size() == 2) {
                items.emplace_back(SequenceOrder { names[0], names[1] });
            }
            break;
        }
        case NodeType::Activate:
        case NodeType::Deactivate: {
            auto ids = refs(item);
            if (ids && !ids->empty() && on_lifelines(item, *ids)) {
                items.emplace_back(
                    SequenceActivation { item.type == NodeType::Activate, (*ids)[0] });
            }
            break;
        }
        case NodeType::SeqNote: {
            const Node* side = item.child(NodeType::NoteSide);
            const Node* text_node = item.child(NodeType::Label);
            const Node* where = side ? side : item.child(NodeType::NoteOver);
            if (text_node && where && where->from < text_node->from) {
                // `note over a b "text"`: the order before the text came first, as in a view.
                std::string at = side ? std::string(text(*side)) + " of " : "over ";
                report(Severity::Error, span(item),
                    "The note's text comes first: write note " + std::string(text(*text_node)) + " "
                        + at + participants_text(item));
                break;
            }
            auto ids = refs(item);
            if (!ids || ids->empty() || !on_lifelines(item, *ids)) {
                break;
            }
            NotePosition position = !side ? NotePosition::Over
                : text(*side) == "left"   ? NotePosition::Left
                                          : NotePosition::Right;
            items.emplace_back(SequenceNote { position, *ids, label(item).value_or("") });
            break;
        }
        case NodeType::Divider:
            items.emplace_back(SequenceDivider { label(item) });
            break;
        case NodeType::Delay:
            items.emplace_back(SequenceDelay { label(item) });
            break;
        case NodeType::Ref: {
            const Node* label_node = item.child(NodeType::Label);
            const Node* first = item.child(NodeType::QualifiedName);
            if (label_node && first && first->from < label_node->from) {
                // `ref over a b "label"`: the label came first, as in a note.
                report(Severity::Error, span(item),
                    "The ref's label comes first: write ref " + std::string(text(*label_node))
                        + " over " + participants_text(item));
                break;
            }
            auto ids = refs(item);
            if (ids && !ids->empty() && on_lifelines(item, *ids)) {
                items.emplace_back(SequenceRef { *ids, label(item).value_or("") });
            }
            break;
        }
        case NodeType::Frame: {
            const Node* kind = item.child(NodeType::FrameKind);
            if (!kind) {
                break;
            }
            SequenceFrame frame;
            auto k = text(*kind);
            frame.frame = k == "alt" ? FrameKind::Alt
                : k == "opt"         ? FrameKind::Opt
                : k == "loop"        ? FrameKind::Loop
                : k == "par"         ? FrameKind::Par
                : k == "critical"    ? FrameKind::Critical
                : k == "break"       ? FrameKind::Break
                : k == "seq"         ? FrameKind::Seq
                : k == "strict"      ? FrameKind::Strict
                : k == "neg"         ? FrameKind::Neg
                : k == "assert"      ? FrameKind::Assert
                : k == "ignore"      ? FrameKind::Ignore
                : k == "consider"    ? FrameKind::Consider
                                     : FrameKind::Group;
            // These four say one thing of one fragment: an `else` would add a second.
            const bool one_section = frame.frame == FrameKind::Neg
                || frame.frame == FrameKind::Assert || frame.frame == FrameKind::Ignore
                || frame.frame == FrameKind::Consider;
            head = span(*kind);
            std::optional<std::string> pending;
            for (const auto& c : item.children) {
                if (c.type == NodeType::Label) {
                    pending = unquote(text(c));
                    if (frame.sections.empty()) {
                        head->to = span(c).to;
                    }
                } else if (c.type == NodeType::Else) {
                    pending.reset();
                    if (one_section) {
                        report(Severity::Error, span(c),
                            "`" + std::string(k)
                                + "` has one section: remove the else, or write a frame of its "
                                  "own");
                    }
                } else if (c.type == NodeType::SeqBody) {
                    if (one_section && !frame.sections.empty()) {
                        continue; // reported at its else
                    }
                    frame.sections.push_back(
                        { pending, sequence_items(c, scope, sections.emplace_back()) });
                    pending.reset();
                }
            }
            items.emplace_back(std::move(frame));
            break;
        }
        default:
            break;
        }
        if (items.size() > written.size()) {
            written.push_back({ span(item), head, std::move(sections) });
        }
    }
    return items;
}

std::vector<std::string> Lowering::step_names(const Node& item)
{
    std::vector<std::string> out;
    for (const Node* n : item.all(NodeType::Name)) {
        out.emplace_back(text(*n));
        step_refs_.emplace_back(out.back(), span(*n));
    }
    return out;
}

std::optional<SequenceMessage> Lowering::message(
    const Node& item, const std::vector<std::string>& scope)
{
    const Node* arrow = item.child(NodeType::MessageArrow);
    std::vector<const Node*> ends;
    for (const auto& c : item.children) {
        if (c.type == NodeType::QualifiedName || c.type == NodeType::Gate) {
            ends.push_back(&c);
        }
    }
    if (ends.size() < 2 || !arrow) {
        return std::nullopt;
    }
    SequenceMessage m;
    auto a = text(*arrow);
    m.style = a == "->>" ? MessageStyle::Async
        : a == "-->"     ? MessageStyle::Reply
                         : MessageStyle::Sync;
    m.label = item.child(NodeType::Label)
        ? std::optional(unquote(text(*item.child(NodeType::Label))))
        : std::nullopt;
    bool ok = true;
    // Each end: `[` starts a message from outside and `]` ends one going outside; `found` starts
    // a message from no known sender and `lost` ends one that never arrives.
    auto end = [&](const Node& node, bool source, ElementId& id, MessageEnd& kind) {
        const std::string_view written = text(node);
        if (node.type == NodeType::Gate) {
            if ((written == "[") != source) {
                report(Severity::Error, span(node),
                    source ? "A message from outside the scenario starts at its left side: [ -> web"
                           : "A message out of the scenario ends at its right side: web -> ]");
                ok = false;
            }
            kind = MessageEnd::Gate;
            return;
        }
        if (written == "lost" || written == "found") {
            if ((written == "found") != source) {
                report(Severity::Error, span(node),
                    written == "lost" ? "A lost message ends at lost: web -> lost \"…\""
                                      : "A found message starts at found: found -> web \"…\"");
                ok = false;
                return;
            }
            if (auto path = qualified(&node); path && resolve(*path, scope)) {
                report(Severity::Warning, span(node),
                    "\"" + std::string(written) + "\" here is a " + std::string(written)
                        + " message's end, not the element of that name: rename the element to "
                          "send it messages");
            }
            kind = written == "lost" ? MessageEnd::Lost : MessageEnd::Found;
            return;
        }
        auto resolved = resolve_element(node, scope);
        if (!resolved) {
            ok = false;
            return;
        }
        id = std::move(*resolved);
    };
    end(*ends[0], true, m.from, m.from_end);
    end(*ends[1], false, m.to, m.to_end);
    if (!ok) {
        return std::nullopt;
    }
    if (m.from_end != MessageEnd::Lifeline && m.to_end != MessageEnd::Lifeline) {
        report(Severity::Error, span(item), "A message has a participant at one end at least");
        return std::nullopt;
    }
    for (const auto& c : item.children) {
        if (c.type == NodeType::Keyword && text(c) == "new") {
            if (m.to_end != MessageEnd::Lifeline) {
                report(Severity::Error, span(c),
                    "`new` creates the participant the message goes to: a -> new b");
                return std::nullopt;
            }
            m.create = true;
        }
    }
    // A lifeline starts at the message that creates it and ends at its destroy, in the order the
    // steps are written.
    for (const ElementId* id : { &m.from, &m.to }) {
        if (!id->empty() && destroyed_.contains(*id)) {
            report(Severity::Error, span(item), destroyed_message(*id));
            return std::nullopt;
        }
    }
    if (m.create && m.from == m.to) {
        report(Severity::Error, span(item),
            "A message cannot create the participant that sends it: remove new");
        return std::nullopt;
    }
    if (m.create && seen_.contains(m.to)) {
        report(Severity::Error, span(item),
            "\"" + m.to
                + "\" takes part above, so this message cannot create it: the message that creates "
                  "a "
                  "participant is its first step");
        return std::nullopt;
    }
    if (coregion_on_ && m.from != *coregion_on_ && m.to != *coregion_on_) {
        report(Severity::Error, span(item),
            "A coregion's steps are on its lifeline: this message neither starts nor ends at \""
                + *coregion_on_ + "\"; move it out of the coregion");
        return std::nullopt;
    }
    for (const ElementId* id : { &m.from, &m.to }) {
        if (!id->empty()) {
            seen_.insert(*id);
        }
    }
    if (const Node* name = item.child(NodeType::Name)) {
        std::string n(text(*name));
        // A message's name reads as an element's or a scenario's where a constraint names it
        // (`time "t" at web`), from the scenario's scope out. Elements are all lowered by now, and
        // every scenario's id is known.
        bool taken = false;
        for (std::size_t depth = scope.size() + 1; depth-- > 0 && !taken;) {
            std::string path;
            for (std::size_t k = 0; k < depth; ++k) {
                path += scope[k] + ".";
            }
            path += n;
            taken = result_.model.elements.contains(path) || scenario_ids_.contains(path);
        }
        if (is_step_word(n) || taken) {
            report(Severity::Error, span(*name),
                "\"" + n + (taken ? "\" is an element's or a scenario's name" : "\" starts a step")
                    + ", so it cannot name a message: name it " + n + "_msg or another name");
            refused_names_.insert(std::move(n));
        } else if (!step_names_.insert(n).second) {
            report(Severity::Error, span(*name),
                "Another message in this scenario is named \"" + n + "\"");
        } else {
            m.name = std::move(n);
        }
    }
    return m;
}

} // namespace dd::dsl::lowering
