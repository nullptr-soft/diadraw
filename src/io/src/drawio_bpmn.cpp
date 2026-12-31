#include "drawio_bpmn.hpp"

#include <algorithm>
#include <array>

#include "diadraw/base/text.hpp"

namespace dd::io::drawio_bpmn {

namespace {

    /// Whether a style's key has this value.
    bool is(const Values& values, std::string_view key, std::string_view value)
    {
        const std::string* v = value_of(values, key);
        return v && *v == value;
    }

    /// Whether a style's key is on (`1`).
    bool flag(const Values& values, std::string_view key) { return is(values, key, "1"); }

    /// Whether the name is in the list.
    bool has_name(const std::vector<std::string>& names, std::string_view name)
    {
        return std::find(names.begin(), names.end(), name) != names.end();
    }

    /// The `shape` of a style, or empty text.
    std::string_view shape_of(const Values& style)
    {
        const std::string* s = value_of(style, "shape");
        return s ? std::string_view(*s) : std::string_view();
    }

    /// draw.io's event `symbol` as a BPMN trigger; empty for none (`general`, and `terminate2`,
    /// which draw.io's plain end event uses).
    std::optional<std::string> trigger_of(const Values& style)
    {
        const std::string* symbol = value_of(style, "symbol");
        if (!symbol || *symbol == "general" || *symbol == "none" || *symbol == "terminate2") {
            return std::string();
        }
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 13> kTriggers { {
            { "message", "message" },
            { "timer", "timer" },
            { "conditional", "conditional" },
            { "signal", "signal" },
            { "escalation", "escalation" },
            { "error", "error" },
            { "compensation", "compensation" },
            { "cancel", "cancel" },
            { "link", "link" },
            { "terminate", "terminate" },
            { "multiple", "multiple" },
            { "parallelMultiple", "parallelmultiple" },
            { "star", "multiple" },
        } };
        for (const auto& [drawio, bpmn] : kTriggers) {
            if (*symbol == drawio) {
                return std::string(bpmn);
            }
        }
        return std::nullopt; // a symbol BPMN events do not have
    }

    /// The loop and compensation markers of an activity.
    void add_markers(const Values& style, std::vector<NamedValue>& facts)
    {
        if (flag(style, "isLoopStandard")) {
            facts.emplace_back("loop", "standard");
        } else if (flag(style, "isLoopMultiParallel")) {
            facts.emplace_back("loop", "parallel");
        } else if (flag(style, "isLoopMultiSeq")) {
            facts.emplace_back("loop", "sequential");
        }
        if (flag(style, "isLoopComp")) {
            facts.emplace_back("compensation", "true");
        }
    }

    /// The kind of an event, by its outline and the symbol in it, or nothing when it is not one.
    std::optional<Kind> event_kind(const Values& style)
    {
        const std::string* outline = value_of(style, "outline");
        auto trigger = trigger_of(style);
        if (!outline || !trigger) {
            return std::nullopt;
        }
        Kind k;
        bool interrupting = true;
        if (*outline == "standard" || *outline == "eventInt") {
            k.kind = "start";
        } else if (*outline == "eventNonint") {
            k.kind = "start";
            interrupting = false;
        } else if (*outline == "catching") {
            k.kind = "catch";
        } else if (*outline == "boundInt") {
            k.kind = "boundary";
        } else if (*outline == "boundNonint") {
            k.kind = "boundary";
            interrupting = false;
        } else if (*outline == "throwing") {
            k.kind = "throw";
        } else if (*outline == "end") {
            k.kind = "end";
        } else {
            return std::nullopt;
        }
        k.boundary = k.kind == "boundary";
        if (!trigger->empty()) {
            k.facts.emplace_back("trigger", *trigger);
        }
        if (!interrupting) {
            k.facts.emplace_back("interrupting", "false");
        }
        return k;
    }

    /// The kind of a gateway, by its type or, in the older shapes, by its symbol.
    std::optional<Kind> gateway_kind(const Values& style)
    {
        Kind k;
        if (const std::string* type = value_of(style, "gwType")) {
            if (*type == "exclusive" || *type == "parallel" || *type == "complex") {
                k.kind = *type;
                return k;
            }
        }
        // BPMN 1 shapes name the gateway in their symbol.
        const std::string* symbol = value_of(style, "symbol");
        const std::string* outline = value_of(style, "outline");
        if (symbol) {
            if (*symbol == "exclusiveGw") {
                k.kind = "exclusive";
            } else if (*symbol == "parallelGw") {
                k.kind = "parallel";
            } else if (*symbol == "complexGw") {
                k.kind = "complex";
            }
            if (!k.kind.empty()) {
                return k;
            }
        }
        const std::string_view o = outline ? std::string_view(*outline) : std::string_view("none");
        const std::string_view s = symbol ? std::string_view(*symbol) : std::string_view("none");
        if (o == "none" && s == "none") {
            k.kind = "exclusive"; // BPMN's plain diamond, drawn without its X
            k.markerless = true;
        } else if (o == "end" && s == "general") {
            k.kind = "inclusive";
        } else if (o == "catching" && s == "multiple") {
            k.kind = "eventbased";
        } else if (o == "standard" && s == "multiple") {
            k.kind = "eventbased";
            k.facts.emplace_back("instantiate", "true");
        } else if (o == "standard" && s == "parallelMultiple") {
            k.kind = "eventbased";
            k.facts.emplace_back("instantiate", "true");
            k.facts.emplace_back("parallel", "true");
        } else {
            // draw.io's diamonds with event markers, which BPMN does not define: BPMN's plain
            // diamond, an exclusive gateway drawn without its marker (the importer says so).
            k.kind = "exclusive";
            k.approximate = true;
            k.markerless = true;
        }
        return k;
    }

    /// The kind of an activity, by its type and markers and by whether something is drawn inside
    /// it.
    std::optional<Kind> activity_kind(const Values& style, const Context& context)
    {
        Kind k;
        const std::string* marker = value_of(style, "taskMarker");
        const std::string_view m
            = marker ? std::string_view(*marker) : std::string_view("abstract");
        const std::string* type = value_of(style, "bpmnShapeType");
        const bool collapsed = flag(style, "isLoopSub");
        if (type && *type == "call") {
            k.kind = "callactivity";
            static constexpr std::array<std::pair<std::string_view, std::string_view>, 4> kCalls {
                { { "user", "usertask" }, { "manual", "manualtask" },
                    { "businessRule", "businessruletask" }, { "script", "scripttask" } }
            };
            // draw.io draws a call to a global task and an expanded call alike: with nothing inside
            // it, it calls a task (BPMN's "Call Activity"); holding a process, or collapsed, a
            // process.
            std::string calls = collapsed || context.has_children ? "process" : "task";
            for (const auto& [drawio, bpmn] : kCalls) {
                if (m == drawio) {
                    calls = std::string(bpmn);
                }
            }
            k.facts.emplace_back("calls", calls);
        } else if (type && *type == "transaction") {
            k.kind = "transaction";
        } else if (type && *type == "subprocess") {
            k.kind = "eventsubprocess";
            const std::string* outline = value_of(style, "outline");
            auto trigger = trigger_of(style);
            if (outline && trigger && (*outline == "eventInt" || *outline == "eventNonint")) {
                k.start = StartEvent { *trigger, *outline == "eventInt" };
            }
        } else if (flag(style, "isAdHoc")) {
            k.kind = "adhocsubprocess";
        } else if (collapsed || context.has_children) {
            k.kind = "subprocess";
        } else {
            static constexpr std::array<std::pair<std::string_view, std::string_view>, 8> kTasks { {
                { "abstract", "task" },
                { "user", "usertask" },
                { "service", "servicetask" },
                { "send", "sendtask" },
                { "receive", "receivetask" },
                { "manual", "manualtask" },
                { "businessRule", "businessruletask" },
                { "script", "scripttask" },
            } };
            k.kind = "task";
            for (const auto& [drawio, bpmn] : kTasks) {
                if (m == drawio) {
                    k.kind = std::string(bpmn);
                }
            }
        }
        add_markers(style, k.facts);
        return k;
    }

} // namespace

bool is_bpmn_shape(const Values& style) { return shape_of(style).starts_with("mxgraph.bpmn."); }

std::optional<Kind> vertex_kind(
    const std::vector<std::string>& names, const Values& style, const Context& context)
{
    const std::string_view shape = shape_of(style);
    if (shape == "mxgraph.bpmn.event") {
        return event_kind(style);
    }
    if (shape == "mxgraph.bpmn.gateway2") {
        return gateway_kind(style);
    }
    if (shape == "mxgraph.bpmn.shape") {
        // BPMN 1 shapes: a gateway when its symbol or perimeter says so, else an event.
        const std::string* symbol = value_of(style, "symbol");
        const bool gateway
            = (symbol && symbol->ends_with("Gw")) || is(style, "perimeter", "rhombusPerimeter");
        return gateway ? gateway_kind(style) : event_kind(style);
    }
    if (shape == "mxgraph.bpmn.task2" || shape == "mxgraph.bpmn.task") {
        return activity_kind(style, context);
    }
    if (shape == "mxgraph.bpmn.data2" || shape == "mxgraph.bpmn.data") {
        Kind k;
        const std::string* transfer = value_of(style, "bpmnTransferType");
        k.kind = transfer && *transfer == "input" ? "datainput"
            : transfer && *transfer == "output"   ? "dataoutput"
                                                  : "dataobject";
        if (flag(style, "isCollection")) {
            k.facts.emplace_back("collection", "true");
        }
        return k;
    }
    if (shape == "mxgraph.bpmn.conversation2" || shape == "mxgraph.bpmn.conversation") {
        Kind k;
        const bool sub = flag(style, "isLoopSub");
        if (is(style, "bpmnConversationType", "call")) {
            k.kind = "callconversation";
            k.facts.emplace_back("calls", sub ? "collaboration" : "conversation");
        } else {
            k.kind = sub ? "subconversation" : "conversation";
        }
        return k;
    }
    if (!context.bpmn_page) {
        return std::nullopt;
    }
    // On a BPMN page the general shapes draw.io's BPMN palette uses mean BPMN too.
    if (shape == "datastore") {
        return Kind { "datastore", { }, std::nullopt, false, false };
    }
    if (shape == "message") {
        return Kind { "message", { }, std::nullopt, false, false };
    }
    if (shape == "mxgraph.flowchart.annotation_1" || shape == "mxgraph.flowchart.annotation_2") {
        return Kind { "annotation", { }, std::nullopt, false, false };
    }
    if (is_swimlane(names, style)) {
        Kind k;
        k.kind = context.in_swimlane ? "lane" : "pool";
        if (k.kind == "pool" && flag(style, "isCollection")) {
            k.facts.emplace_back("multiple", "true");
        }
        return k;
    }
    // draw.io's group: a dashed, unfilled, rounded box with the dash-dot pattern.
    if (is(style, "dashed", "1") && is(style, "dashPattern", "8 3 1 3")
        && is(style, "fillColor", "none")) {
        return Kind { "group", { }, std::nullopt, false, false };
    }
    return std::nullopt;
}

bool is_boundary_event(const Values& style)
{
    const std::string_view shape = shape_of(style);
    if (shape != "mxgraph.bpmn.event" && shape != "mxgraph.bpmn.shape") {
        return false;
    }
    const std::string* outline = value_of(style, "outline");
    return outline && (*outline == "boundInt" || *outline == "boundNonint");
}

bool is_start_or_end_event(const Values& style)
{
    // Asked of the one classifier, which reads events without looking at the page.
    const auto k = vertex_kind({ }, style, Context { });
    return k && (k->kind == "start" || k->kind == "end");
}

bool is_activity(std::string_view kind)
{
    return (kind.ends_with("task") && kind != "choreographytask") || kind == "subprocess"
        || kind == "transaction" || kind == "adhocsubprocess" || kind == "eventsubprocess"
        || kind == "callactivity";
}

bool is_data(std::string_view kind)
{
    return kind == "dataobject" || kind == "datainput" || kind == "dataoutput"
        || kind == "datastore";
}

bool is_swimlane(const std::vector<std::string>& names, const Values& style)
{
    const std::string_view shape = shape_of(style);
    return has_name(names, "swimlane") || shape == "mxgraph.bpmn.swimlane" || shape == "swimlane";
}

std::pair<std::string, std::optional<std::string>> split_state(std::string_view label)
{
    const std::string_view text = trim(label);
    if (text.size() < 3 || text.back() != ']') {
        return { std::string(text), std::nullopt };
    }
    // The bracket that opens the last one, so a state may hold brackets: `Order [a [b]]`.
    std::size_t open = std::string_view::npos;
    int depth = 0;
    for (std::size_t i = text.size(); i-- > 0;) {
        if (text[i] == ']') {
            ++depth;
        } else if (text[i] == '[' && --depth == 0) {
            open = i;
            break;
        }
    }
    if (open == std::string_view::npos || open == 0) {
        return { std::string(text), std::nullopt };
    }
    const std::string_view state = trim(text.substr(open + 1, text.size() - open - 2));
    if (state.empty()) {
        return { std::string(text), std::nullopt };
    }
    return { std::string(trim(text.substr(0, open))), std::string(state) };
}

bool is_choreography(const Values& container, const std::vector<const Values*>& children)
{
    if (!is(container, "childLayout", "stackLayout")) {
        return false;
    }
    int tasks = 0, bands = 0;
    for (const Values* c : children) {
        const std::string_view shape = shape_of(*c);
        if (shape == "mxgraph.bpmn.task2") {
            ++tasks;
        } else if (shape == "mxgraph.basic.rect") {
            ++bands;
        } else {
            return false;
        }
    }
    return tasks == 1 && bands >= 2;
}

Choreography choreography(
    const Values& container, const Values& task, const std::vector<Band>& bands)
{
    Choreography c;
    // A call choreography has the thick border of a call activity.
    const std::string* width = value_of(container, "strokeWidth");
    const bool call = width && js_to_number(*width) >= 3;
    const bool collapsed = flag(task, "isLoopSub");
    if (call) {
        c.kind.kind = "callchoreography";
        c.kind.facts.emplace_back("calls", collapsed ? "choreography" : "choreographytask");
    } else {
        c.kind.kind = collapsed ? "subchoreography" : "choreographytask";
    }
    add_markers(task, c.kind.facts);
    for (const Band& b : bands) {
        if (b.participant.empty()) {
            continue;
        }
        c.participants.push_back(b.participant);
        if (!b.grey && !c.initiator) {
            c.initiator = b.participant;
        }
    }
    return c;
}

Line line_kind(
    const Values& style, std::string_view label, std::string_view source, std::string_view target)
{
    Line line;
    if (drawio::is_double_line(style)) {
        line.kind = "conversationlink";
        return line;
    }
    const std::string* start = value_of(style, "startArrow");
    const std::string* end = value_of(style, "endArrow");
    auto arrow = [](const std::string* a) { return a && !a->empty() && *a != "none"; };
    if (is(style, "dashed", "1")) {
        if (start && *start == "oval") {
            line.kind = "messageflow";
            line.notation_start = true;
            return line;
        }
        if (is_data(source) || is_data(target)) {
            line.kind = "dataassociation"; // input or output follows from which end is the data
            return line;
        }
        line.kind = "association";
        const bool to_end = !end || arrow(end); // draw.io's default end is an arrow
        if (arrow(start) && to_end) {
            line.facts.emplace_back("towards", "both");
        } else if (to_end) {
            line.facts.emplace_back("towards", "target");
        } else if (arrow(start)) {
            line.facts.emplace_back("towards", "target");
            line.reversed = true; // drawn from its target: the importer swaps the ends
        }
        return line;
    }
    // A sequence flow: a plain line, conditional with a mini-diamond at its start, default with a
    // slash.
    if (start && (*start == "diamondThin" || *start == "diamond")) {
        line.facts.emplace_back("condition", std::string(label));
        line.notation_start = true;
    } else if (start && *start == "dash") {
        line.facts.emplace_back("default", "true");
        line.notation_start = true;
    }
    return line;
}

} // namespace dd::io::drawio_bpmn
