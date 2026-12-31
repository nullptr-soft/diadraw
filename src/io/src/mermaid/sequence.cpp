// Mermaid sequence diagrams (`sequenceDiagram`): participants, messages, activations, notes,
// frames and lifelines created and destroyed, as a scenario drawn in a sequence view. Participants
// get the kinds the PlantUML import gives the same keywords.

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "mermaid.hpp"

namespace dd::io::mermaid {

using js::Regex;

namespace {

    struct ParticipantSpec {
        std::string_view keyword, kind, shape;
    };

    /// The participant types, as the PlantUML import reads its own: Mermaid's are the same words.
    const ParticipantSpec& participant_spec(std::string_view keyword)
    {
        static constexpr ParticipantSpec kSpecs[]
            = { { "participant", "component", "rect" }, { "actor", "person", "actor" },
                  { "boundary", "component", "circle" }, { "control", "component", "circle" },
                  { "entity", "component", "circle" }, { "database", "database", "" },
                  { "collections", "component", "rect" }, { "queue", "queue", "" } };
        for (const auto& s : kSpecs) {
            if (s.keyword == keyword) {
                return s;
            }
        }
        return kSpecs[0];
    }

    /// An arrow: the style of the message it draws, and what Mermaid draws that the language does
    /// not.
    struct ArrowSpec {
        std::string_view arrow;
        MessageStyle style;
        /// Why the arrow is drawn otherwise, or empty.
        std::string_view differs;
    };

    constexpr ArrowSpec kArrows[] = {
        { "<<-->>", MessageStyle::Reply, "a message both ways is drawn one way" },
        { "<<->>", MessageStyle::Sync, "a message both ways is drawn one way" },
        { "-->>", MessageStyle::Reply, "" },
        { "->>", MessageStyle::Sync, "" },
        { "-->", MessageStyle::Reply, "" },
        { "->", MessageStyle::Sync, "" },
        { "--x", MessageStyle::Reply, "a cross at the end is drawn as an arrowhead" },
        { "-x", MessageStyle::Sync, "a cross at the end is drawn as an arrowhead" },
        { "--)", MessageStyle::Async, "a dotted asynchronous message is drawn solid" },
        { "-)", MessageStyle::Async, "" },
    };

    /// One open `loop`, `alt`, … (a frame), or a `rect` or `box` (no frame: what a rect holds goes
    /// to the level around it, and a box holds only participants).
    struct Open {
        std::optional<FrameKind> frame;
        std::vector<FrameSection> sections;
    };

    /// `a->>+b: text` split at its arrow: the arrow is the longest spelling at the first place one
    /// starts after some text, as Mermaid's lexer reads it. A scan, not a pattern: a name may hold
    /// dashes, and a pattern that tried each split would recurse or backtrack on a long line.
    struct MessageParts {
        std::string_view from;
        const ArrowSpec* arrow = nullptr;
        char activation = 0; // '+', '-' or none
        std::string_view to;
        std::optional<std::string_view> text;
    };

    /// A participant name as Mermaid's lexer reads one: none of `+<=>:,;`, no arrow inside it, and
    /// no dash at either end (that dash belongs to an arrow or an activation).
    bool message_name(std::string_view name)
    {
        if (name.empty() || name.front() == '-' || name.back() == '-') {
            return false;
        }
        if (name.find_first_of("+<=>:,;") != std::string_view::npos) {
            return false;
        }
        for (std::size_t at = 0; at < name.size(); ++at) {
            if (name[at] == '-') {
                for (const auto& a : kArrows) {
                    if (name.substr(at).starts_with(a.arrow)) {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    /// Splits a message at the first arrow in it, taking the longest that fits there. Nothing for a
    /// line that is not a message.
    std::optional<MessageParts> message_parts(std::string_view t)
    {
        for (std::size_t at = 1; at < t.size(); ++at) {
            if (t[at - 1] == ':') {
                return std::nullopt; // text before any arrow: not a message
            }
            const ArrowSpec* best = nullptr;
            for (const auto& a : kArrows) {
                if (t.substr(at).starts_with(a.arrow)
                    && (!best || a.arrow.size() > best->arrow.size())) {
                    best = &a;
                }
            }
            if (!best) {
                continue;
            }
            MessageParts parts;
            parts.from = js_trim(t.substr(0, at));
            if (!message_name(parts.from)) {
                return std::nullopt;
            }
            parts.arrow = best;
            std::string_view rest = js_trim(t.substr(at + best->arrow.size()));
            if (!rest.empty() && (rest.front() == '+' || rest.front() == '-')) {
                parts.activation = rest.front();
                rest = js_trim(rest.substr(1));
            }
            const std::size_t colon = rest.find(':');
            parts.to = js_trim(rest.substr(0, colon));
            if (!message_name(parts.to)) {
                return std::nullopt;
            }
            if (colon != std::string_view::npos) {
                parts.text = rest.substr(colon + 1);
            }
            return parts;
        }
        return std::nullopt;
    }

    /// `participant` or `actor`, then `name`, `name as Label` or `name@{ "type": "database" }` with
    /// an optional `as Label`: the name, the configuration and the label.
    struct ParticipantParts {
        std::string_view name;
        std::string_view config;
        std::optional<std::string_view> label;
    };

    /// Splits a declaration into those parts, from what is after `participant` or `actor`.
    ParticipantParts participant_parts(std::string_view t)
    {
        ParticipantParts parts;
        std::string_view rest = t;
        if (const std::size_t at = t.find("@{"); at != std::string_view::npos) {
            const std::size_t close = t.find('}', at);
            parts.name = js_trim(t.substr(0, at));
            parts.config = t.substr(
                at + 2, close == std::string_view::npos ? std::string_view::npos : close - at - 2);
            rest = close == std::string_view::npos ? std::string_view()
                                                   : js_trim(t.substr(close + 1));
            if (starts_with_ascii_icase(rest, "as") && rest.size() > 2 && is_ascii_space(rest[2])) {
                parts.label = js_trim(rest.substr(2));
            }
            return parts;
        }
        // `as` alone between blanks splits the name from its label; a name without one may hold
        // blanks.
        for (std::size_t at = 1; at + 3 < t.size(); ++at) {
            if (starts_with_ascii_icase(t.substr(at), "as") && is_ascii_space(t[at - 1])
                && is_ascii_space(t[at + 2])) {
                parts.name = js_trim(t.substr(0, at));
                parts.label = js_trim(t.substr(at + 2));
                return parts;
            }
        }
        parts.name = js_trim(t);
        return parts;
    }

} // namespace

void Reader::read_sequence()
{
    static const Regex kParticipant(R"re(^(create\s+)?(participant|actor)\s)re", "i");
    static const Regex kConfigType(R"re(type"?\s*:\s*"?(\w+))re");
    static const Regex kDestroy(R"re(^destroy\s+(.+)$)re", "i");
    static const Regex kActivate(R"re(^(activate|deactivate)\s+(.+)$)re", "i");
    static const Regex kAutonumber(R"re(^autonumber\b\s*(.*)$)re", "i");
    static const Regex kNote(R"re(^note\s+(left\s+of|right\s+of|over)\s([^:]*):(.*)$)re", "i");
    static const Regex kOpen(
        R"re(^(loop|alt|opt|par|par_over|critical|break|rect|box)\b\s*(.*)$)re", "i");
    static const Regex kSection(R"re(^(else|and|option)\b\s*(.*)$)re", "i");
    static const Regex kEnd(R"re(^end$)re", "i");
    static const Regex kStyling(R"re(^(links?|properties|details)\s[^:]*:)re", "i");

    std::map<std::string, ElementId, std::less<>> ids; // participant id → element id
    std::vector<std::string> include;
    std::vector<SequenceItem> root;
    std::vector<Open> open;
    bool autonumber = false;
    std::set<ElementId, std::less<>> created, seen, destroyed;
    std::vector<ElementId>
        destroy_after; // `destroy x`: x goes after the next message it takes part in

    auto items = [&]() -> std::vector<SequenceItem>& {
        for (auto it = open.rbegin(); it != open.rend(); ++it) {
            if (!it->sections.empty()) {
                return it->sections.back().items;
            }
        }
        return root;
    };
    auto participant = [&](std::string_view raw, std::string_view keyword = "participant",
                           std::optional<std::string> label = std::nullopt) -> ElementId {
        std::string name(js_trim(raw));
        if (auto it = ids.find(name); it != ids.end()) {
            return it->second;
        }
        const ParticipantSpec& spec = participant_spec(keyword);
        ElementInit init;
        init.kind = std::string(spec.kind);
        init.name = label && !label->empty() ? *label : name;
        init.local = name;
        if (!spec.shape.empty()) {
            init.shape = std::string(spec.shape);
        }
        ElementId id = b.add_element(name, std::move(init));
        ids.emplace(name, id);
        include.push_back(name);
        return id;
    };
    // Whether a step may name these participants: none of them destroyed. A participant created
    // with `create` that takes part before the message to it loses its `create`.
    auto alive = [&](const SourceLine& line, const std::vector<ElementId>& who,
                     const ElementId* creates = nullptr) {
        for (const auto& id : who) {
            if (destroyed.contains(id)) {
                b.drop("A step after " + id + " is destroyed: " + line.text, line.line,
                    "sequence:after destroy");
                return false;
            }
        }
        for (const auto& id : who) {
            seen.insert(id);
            if (created.erase(id) && !(creates && *creates == id)) {
                b.drop("create " + id + " (it takes part before it is created)", line.line,
                    "sequence:create");
            }
        }
        return true;
    };
    auto after_step = [&](const std::vector<ElementId>& who) {
        for (auto it = destroy_after.begin(); it != destroy_after.end();) {
            if (std::find(who.begin(), who.end(), *it) == who.end()) {
                ++it;
                continue;
            }
            items().push_back(SequenceDestroy { *it });
            destroyed.insert(*it);
            it = destroy_after.erase(it);
        }
    };

    for (const auto& line : doc.lines) {
        std::string t = line.text;
        if (!t.empty() && t.back() == ';') {
            t.pop_back();
        }
        if (auto m = kParticipant.exec(t)) {
            std::string keyword = js::to_lower(m->view(2));
            const ParticipantParts parts
                = participant_parts(std::string_view(t).substr(m->view(0).size()));
            std::optional<std::string> label;
            if (parts.label) {
                label = label_text(*parts.label);
            }
            // `participant db@{ "type": "database" }`: the type in its configuration.
            if (auto type = kConfigType.exec(parts.config)) {
                keyword = js::to_lower(type->view(1));
            }
            if (parts.name.empty()) {
                b.drop("A participant without a name: " + t, line.line, "sequence:participant");
                continue;
            }
            ElementId id = participant(parts.name, keyword, label);
            if (m->has(1) && !seen.contains(id)) {
                created.insert(id);
            }
            continue;
        }
        if (auto m = kDestroy.exec(t)) {
            ElementId id = participant(m->view(1));
            if (!destroyed.contains(id)) {
                destroy_after.push_back(id);
            }
            continue;
        }
        if (auto m = kActivate.exec(t)) {
            ElementId id = participant(m->view(2));
            if (!alive(line, { id })) {
                continue;
            }
            items().push_back(SequenceActivation { js::to_lower(m->view(1)) == "activate", id });
            continue;
        }
        if (auto m = kAutonumber.exec(t)) {
            const std::string rest = js::to_lower(js_trim(m->view(1)));
            autonumber = rest != "off";
            // `autonumber 1 1` (or `autonumber 1`) is the numbering the view draws anyway.
            const std::string numbers = collapse_whitespace(rest);
            if (autonumber && !numbers.empty() && numbers != "1" && numbers != "1 1") {
                b.drop("Numbering starts at 1 and counts by 1: " + t, line.line,
                    "sequence:autonumber");
            }
            continue;
        }
        if (auto m = kNote.exec(t)) {
            std::string side = js::to_lower(m->view(1));
            NotePosition position = side.starts_with("left") ? NotePosition::Left
                : side.starts_with("right")                  ? NotePosition::Right
                                                             : NotePosition::Over;
            std::vector<ElementId> over;
            const std::string_view names = m->view(2);
            for (std::size_t start = 0; start <= names.size();) {
                const std::size_t comma = names.find(',', start);
                const std::string_view one = js_trim(names.substr(
                    start, comma == std::string_view::npos ? names.npos : comma - start));
                if (!one.empty()) {
                    over.push_back(participant(one));
                }
                if (comma == std::string_view::npos) {
                    break;
                }
                start = comma + 1;
            }
            if (over.empty()) {
                b.drop("A note over no participant: " + t, line.line, "sequence:note");
                continue;
            }
            if (!alive(line, over)) {
                continue;
            }
            items().push_back(SequenceNote { position, over, label_text(m->view(3)) });
            continue;
        }
        if (auto m = kOpen.exec(t)) {
            std::string word = js::to_lower(m->view(1));
            Open o;
            if (word == "box") {
                b.drop("Participant boxes are not imported: box " + std::string(m->view(2)),
                    line.line, "sequence:box");
            } else if (word == "rect") {
                b.drop("Highlighted regions are not imported: rect " + std::string(m->view(2)),
                    line.line, "sequence:rect");
                o.sections.emplace_back();
            } else {
                o.frame = word == "loop"                  ? FrameKind::Loop
                    : word == "alt"                       ? FrameKind::Alt
                    : word == "opt"                       ? FrameKind::Opt
                    : word == "par" || word == "par_over" ? FrameKind::Par
                    : word == "critical"                  ? FrameKind::Critical
                                                          : FrameKind::Break;
                FrameSection section;
                if (std::string label = label_text(m->view(2)); !label.empty()) {
                    section.label = std::move(label);
                }
                o.sections.push_back(std::move(section));
            }
            open.push_back(std::move(o));
            continue;
        }
        if (auto m = kSection.exec(t)) {
            if (open.empty() || !open.back().frame) {
                b.drop("\"" + js::to_lower(m->view(1)) + "\" outside a frame", line.line,
                    "sequence:" + js::to_lower(m->view(1)));
                continue;
            }
            FrameSection section;
            if (std::string label = label_text(m->view(2)); !label.empty()) {
                section.label = std::move(label);
            }
            open.back().sections.push_back(std::move(section));
            continue;
        }
        if (kEnd.test(t)) {
            if (open.empty()) {
                b.drop("Unmatched \"end\"", line.line, "sequence:end");
                continue;
            }
            Open o = std::move(open.back());
            open.pop_back();
            if (o.frame) {
                items().push_back(SequenceFrame { *o.frame, std::move(o.sections) });
            } else if (!o.sections.empty()) {
                auto& to = items();
                for (auto& item : o.sections.front().items) {
                    to.push_back(std::move(item));
                }
            }
            continue;
        }
        if (auto m = message_parts(t)) {
            const ArrowSpec& arrow = *m->arrow;
            if (!arrow.differs.empty()) {
                b.drop(std::string(arrow.differs) + ": " + t, line.line,
                    "sequence:" + std::string(arrow.arrow));
            }
            ElementId from = participant(m->from);
            ElementId to = participant(m->to);
            const bool creates = created.contains(to) && !seen.contains(to) && from != to;
            if (!alive(line, { from, to }, creates ? &to : nullptr)) {
                continue;
            }
            SequenceMessage message {
                .from = from, .to = to, .style = arrow.style, .create = creates
            };
            if (m->text) {
                if (std::string label = label_text(*m->text); !label.empty()) {
                    message.label = std::move(label);
                }
            }
            items().push_back(std::move(message));
            // `a->>+b`: b is activated; `b-->>-a`: b, the sender, is deactivated.
            if (m->activation == '+') {
                items().push_back(SequenceActivation { true, to });
            }
            if (m->activation == '-') {
                items().push_back(SequenceActivation { false, from });
            }
            after_step({ from, to });
            continue;
        }
        if (kStyling.test(t)) {
            b.drop("Participant links and properties are not imported: " + t, line.line,
                "sequence:links");
            continue;
        }
        b.drop("Could not read: " + t, line.line, "sequence:line");
    }
    // Frames still open at the end keep what they hold; a destroy no message followed still ends
    // its lifeline.
    if (!open.empty()) {
        b.drop("A frame is not closed with \"end\"", std::nullopt, "sequence:end");
    }
    while (!open.empty()) {
        Open o = std::move(open.back());
        open.pop_back();
        if (o.frame) {
            items().push_back(SequenceFrame { *o.frame, std::move(o.sections) });
        } else if (!o.sections.empty()) {
            for (auto& item : o.sections.front().items) {
                items().push_back(std::move(item));
            }
        }
    }
    for (const auto& id : destroy_after) {
        root.push_back(SequenceDestroy { id });
    }

    if (include.empty()) {
        b.note("The sequence diagram has nothing to show");
        return;
    }
    ViewInit view;
    view.algorithm = "sequence";
    view.include = std::move(include);
    view.sequence = std::move(root);
    view.autonumber = autonumber;
    b.add_view(doc.title.value_or("sequence"), std::move(view));
}

} // namespace dd::io::mermaid
