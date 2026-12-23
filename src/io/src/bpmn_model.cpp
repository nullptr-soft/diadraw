// Port of packages/import/src/bpmn/model.ts.

#include "bpmn_model.hpp"

#include "diadraw/base/text.hpp"
#include "diadraw/library/builtin.hpp"

namespace dd::io::bpmn {

namespace {
    bool in(std::string_view type, std::initializer_list<std::string_view> set)
    {
        for (auto s : set) {
            if (s == type) {
                return true;
            }
        }
        return false;
    }
} // namespace

bool is_event(std::string_view t)
{
    return in(t,
        { "startEvent", "endEvent", "intermediateCatchEvent", "intermediateThrowEvent",
            "boundaryEvent", "implicitThrowEvent" });
}
bool is_subprocess(std::string_view t)
{
    return in(t, { "subProcess", "transaction", "adHocSubProcess" });
}
bool is_task(std::string_view t) { return library::bpmn_is_activity(t) && !is_subprocess(t); }
bool is_gateway(std::string_view t)
{
    return in(t,
        { "exclusiveGateway", "inclusiveGateway", "parallelGateway", "complexGateway",
            "eventBasedGateway" });
}
bool is_choreography(std::string_view t)
{
    return in(t, { "choreographyTask", "subChoreography", "callChoreography" });
}
bool is_conversation(std::string_view t)
{
    return in(t, { "conversation", "subConversation", "callConversation" });
}
bool is_data(std::string_view t)
{
    return in(t,
        { "dataObjectReference", "dataStoreReference", "dataInput", "dataOutput", "dataStore",
            "message" });
}
bool is_artifact(std::string_view t) { return in(t, { "textAnnotation", "group" }); }
bool is_flow(std::string_view t)
{
    return in(t,
        { "sequenceFlow", "messageFlow", "association", "dataInputAssociation",
            "dataOutputAssociation", "conversationLink" });
}

std::string_view local(std::string_view name)
{
    auto colon = name.find(':');
    return colon == std::string_view::npos ? name : name.substr(colon + 1);
}

std::string escape_attr(std::string_view v)
{
    std::string out;
    for (char c : v) {
        if (c == '&') {
            out += "&amp;";
        } else if (c == '<') {
            out += "&lt;";
        } else if (c == '"') {
            out += "&quot;";
        } else if (c == '\n') {
            out += "&#10;";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string escape_text(std::string_view v)
{
    std::string out;
    for (char c : v) {
        if (c == '&') {
            out += "&amp;";
        } else if (c == '<') {
            out += "&lt;";
        } else if (c == '>') {
            out += "&gt;";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string serialize_xml(const XmlNode& node)
{
    std::string attrs;
    for (const auto& [k, v] : node.attrs) {
        attrs += " " + k + "=\"" + escape_attr(v) + "\"";
    }
    std::string inner;
    for (const auto& c : node.children) {
        inner += serialize_xml(*c);
    }
    inner += escape_text(js_trim(node.text));
    return inner.empty() ? "<" + node.name + attrs + "/>"
                         : "<" + node.name + attrs + ">" + inner + "</" + node.name + ">";
}

std::optional<std::string_view> kind_for_type(std::string_view type, bool triggered_by_event)
{
    if (type == "subProcess" && triggered_by_event) {
        return "eventsubprocess";
    }
    return library::bpmn_kind_for_type(type);
}

std::optional<std::string_view> loop_value(std::string_view loop_element, bool sequential)
{
    if (loop_element == "standardLoopCharacteristics") {
        return "standard";
    }
    if (loop_element == "multiInstanceLoopCharacteristics") {
        return sequential ? "sequential" : "parallel";
    }
    return std::nullopt;
}

} // namespace dd::io::bpmn
