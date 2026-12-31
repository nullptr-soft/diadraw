// Port of packages/import/src/bpmn/export.ts.

#include <algorithm>
#include <functional>
#include <map>
#include <set>

#include "bpmn_model.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/diadraw.h"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/model.hpp"
#include "page_pins.hpp"

namespace dd::io {

using namespace bpmn;

namespace {

    /// Whether the character is an ASCII letter, a digit or an underscore.
    bool is_word(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
            || c == '_';
    }

    /// `props[key]`, or nullptr.
    const std::string* prop(const Properties& props, std::string_view key)
    {
        return props.find(key);
    }
    /// `props[key]` is set and not empty (JavaScript truthiness).
    bool truthy(const std::string* v) { return v && !v->empty(); }

    /// The first value of a fact, or nothing when it is not written.
    std::optional<std::string_view> fact(const Facts& facts, std::string_view name)
    {
        const Fact* f = find_fact(facts, name);
        if (!f || f->values.empty()) {
            return std::nullopt;
        }
        return f->values.back();
    }
    /// Whether a fact has this value.
    bool fact_is(const Facts& facts, std::string_view name, std::string_view value)
    {
        return fact(facts, name) == value;
    }

    /// The bpmn library kind an element is drawn as (`usertask`), or "" for another library's.
    std::string_view bpmn_kind(const Element& e) { return library_local(e.kind, "bpmn"); }

    /// The BPMN type an element is written as: its bpmn kind's (or which of the kind's types it was
    /// read as, `bpmn.element`), else one read from a generic kind (a diagram drawn in DiaDraw with
    /// `start`, `decision`, `pool`…).
    std::string type_of(const Element& e)
    {
        std::string_view k = bpmn_kind(e);
        const std::string* element = prop(e.properties, "bpmn.element");
        if (auto type = library::bpmn_written_type(
                k, element ? std::string_view(*element) : std::string_view())) {
            return std::string(*type);
        }
        return std::string(
            library::bpmn_type_for_generic_kind(k.empty() ? std::string_view(e.kind) : k));
    }

    /// Properties that belong to the export itself, not written as attributes.
    bool is_special(std::string_view k)
    {
        static const std::set<std::string, std::less<>> kSpecial { "bpmn.element", "bpmn.id",
            "bpmn.triggers", "bpmn.definitionIds", "bpmn.timer", "bpmn.script", "bpmn.extensions",
            "bpmn.condition", "bpmn.processName", "bpmn.multiplicity", "bpmn.calledElement",
            "bpmn.isExecutable", "bpmn.processRef", "bpmn.default", "bpmn.messageRef",
            "bpmn.signalRef", "bpmn.errorRef", "bpmn.escalationRef", "bpmn.activityRef",
            "bpmn.link", "bpmn.categoryValueRef", "bpmn.dataObjectRef", "bpmn.sourceRef",
            "bpmn.targetRef" };
        return kSpecial.count(k) > 0;
    }

    /// Whether the BPMN type is a step that sequence flows can join.
    bool is_flow_node(std::string_view t)
    {
        return t.ends_with("Event") || t.ends_with("Task") || t == "task" || t == "callActivity"
            || t == "subProcess" || t == "transaction" || t == "adHocSubProcess"
            || t.ends_with("Gateway") || t == "choreographyTask" || t == "subChoreography"
            || t == "callChoreography";
    }
    /// Whether the BPMN type is an activity of a choreography.
    bool is_choreography_type(std::string_view t)
    {
        return t == "choreographyTask" || t == "subChoreography" || t == "callChoreography";
    }
    /// Whether an element of this BPMN type is a flow element that can name a category value: a
    /// flow node or a data object or store reference (not a message, a data input or output, an
    /// artifact).
    bool takes_category(std::string_view t)
    {
        return is_flow_node(t) || t == "dataObjectReference" || t == "dataStoreReference";
    }
    /// Whether elements of the BPMN type hold others.
    bool is_container_type(std::string_view t)
    {
        return t == "subProcess" || t == "transaction" || t == "adHocSubProcess"
            || t == "subChoreography";
    }

    /// ``id.replace(/[^\w.-]/g, '_').replace(/^(?=[\d.-])/, '_')``, per UTF-16 code unit.
    std::string sanitize(std::string_view id)
    {
        std::string out;
        for (std::size_t i = 0; i < id.size();) {
            char c = id[i];
            if (static_cast<unsigned char>(c) < 0x80) {
                out.push_back(is_word(c) || c == '.' || c == '-' ? c : '_');
                ++i;
                continue;
            }
            std::uint32_t cp = next_code_point(id, i);
            out += cp > 0xFFFF ? "__" : "_";
        }
        if (!out.empty() && ((out[0] >= '0' && out[0] <= '9') || out[0] == '.' || out[0] == '-')) {
            out.insert(0, "_");
        }
        return out;
    }

    /// `s.split(sep)`.
    std::vector<std::string> split_on(std::string_view s, char sep)
    {
        std::vector<std::string> out;
        std::size_t start = 0;
        for (std::size_t i = 0; i <= s.size(); ++i) {
            if (i == s.size() || s[i] == sep) {
                out.emplace_back(s.substr(start, i - start));
                start = i + 1;
            }
        }
        return out;
    }

    using OptId = std::optional<ElementId>;

} // namespace

std::string export_bpmn(const Model& written, const std::vector<BpmnPage>& pages)
{
    // Elements as their kinds draw them: a declared kind comes down to the bpmn kind it is built
    // on, which says the BPMN type.
    Model model = written;
    // A style block for a kind picks the kinds built on it: `style bpmn:exclusive` (a gateway's X)
    // reaches the kinds declared on it.
    const RuleIndex rules(
        written.styles, written.kinds, library::builtin_kind_bases(written.libraries));
    for (const Element& e : written.elements) {
        Element drawn = e;
        apply_declared_kind(written.kinds, drawn);
        // By the library's name, whatever the document's alias for it.
        drawn.kind = library_named(written.libraries, drawn.kind);
        if (drawn != e) {
            std::string id = drawn.id; // before the move: argument order is unspecified
            model.elements.set(std::move(id), std::move(drawn));
        }
    }
    std::vector<const Element*> elements;
    for (const Element& e : model.elements) {
        elements.push_back(&e);
    }
    std::vector<const Relationship*> relationships;
    for (const Relationship& r : model.relationships) {
        relationships.push_back(&r);
    }
    std::map<ElementId, std::string, std::less<>> type;
    for (const Element* e : elements) {
        type[e->id] = type_of(*e);
    }
    auto type_at = [&](std::string_view id) -> std::string {
        auto it = type.find(id);
        return it == type.end() ? std::string() : it->second;
    };

    // XML ids: the original BPMN ids when they are still unique, else the DiaDraw id.
    std::map<ElementId, std::string, std::less<>> xml_id;
    std::set<std::string, std::less<>> taken;
    for (const Element* e : elements) {
        const std::string* original = prop(e->properties, "bpmn.id");
        std::string dotted = e->id;
        for (auto& c : dotted) {
            if (c == '.') {
                c = '_';
            }
        }
        std::string id = original ? *original : sanitize(dotted);
        while (taken.count(id)) {
            id += "_";
        }
        taken.insert(id);
        xml_id[e->id] = id;
    }
    auto xid = [&](std::string_view id) -> std::string {
        auto it = xml_id.find(id);
        return it == xml_id.end() ? std::string("undefined") : it->second;
    };
    std::map<RelationshipId, std::string, std::less<>> rel_ids;
    for (const Relationship* r : relationships) {
        const std::string* original = prop(r->properties, "bpmn.id");
        std::string id = original ? *original : sanitize("Flow_" + r->id);
        while (taken.count(id)) {
            id += "_";
        }
        taken.insert(id);
        rel_ids[r->id] = id;
    }
    auto fresh = [&](const std::string& base) {
        std::string id = base;
        for (int n = 2; taken.count(id); ++n) {
            id = base + "_" + std::to_string(n);
        }
        taken.insert(id);
        return id;
    };

    std::map<OptId, std::vector<const Element*>> children;
    for (const Element* e : elements) {
        children[e->parent].push_back(e);
    }
    auto kids_of = [&](const OptId& id) -> const std::vector<const Element*>& {
        static const std::vector<const Element*> kNone;
        auto it = children.find(id);
        return it == children.end() ? kNone : it->second;
    };
    std::vector<const Element*> pools;
    for (const Element* e : elements) {
        if (type_at(e->id) == "participant") {
            pools.push_back(e);
        }
    }
    auto pool_of = [&](const ElementId& id) -> OptId {
        for (const Element* e = model.elements.find(id); e;
            e = e->parent ? model.elements.find(*e->parent) : nullptr) {
            if (type_at(e->id) == "participant") {
                return e->id;
            }
        }
        return std::nullopt;
    };
    /// The process or sub-process an element's XML goes in (lanes are transparent).
    auto container_of = [&](const ElementId& id) -> OptId {
        auto parent_of = [&](const ElementId& x) -> OptId {
            const Element* e = model.elements.find(x);
            return e ? e->parent : std::nullopt;
        };
        for (OptId p = parent_of(id); p; p = parent_of(*p)) {
            std::string t = type_at(*p);
            if (t == "participant" || is_container_type(t)) {
                return p;
            }
        }
        return std::nullopt;
    };

    /// The element a line's end stands at: its element, or for a line on a line, the element that
    /// line leaves from (an association to a flow goes where the flow does).
    auto anchor = [&](const Endpoint& end) -> ElementId {
        Endpoint at = end;
        for (std::size_t hops = 0; at.relationship && hops <= relationships.size(); ++hops) {
            const Relationship* r = model.relationships.find(*at.relationship);
            if (!r) {
                return ElementId { };
            }
            at = r->source;
        }
        return at.element;
    };
    /// An end's XML id: its element's, or its line's.
    auto end_ref = [&](const Endpoint& end) -> std::string {
        if (!end.relationship) {
            return xid(end.element);
        }
        auto it = rel_ids.find(*end.relationship);
        return it == rel_ids.end() ? std::string("undefined") : it->second;
    };

    std::vector<std::pair<std::string, std::string>> xmlns;
    auto collect_xmlns = [&](const Properties& props) {
        for (const auto& [k, v] : props) {
            if (!k.starts_with("bpmn.xmlns.")) {
                continue;
            }
            std::string prefix = k.substr(11);
            bool found = false;
            for (auto& [p, uri] : xmlns) {
                if (p == prefix) {
                    uri = v;
                    found = true;
                }
            }
            if (!found) {
                xmlns.emplace_back(prefix, v);
            }
        }
    };
    for (const Element* e : elements) {
        collect_xmlns(e->properties);
    }
    for (const Relationship* r : relationships) {
        collect_xmlns(r->properties);
    }

    /// Whether an element's or a line's kind is one of the bpmn library's, whose facts say
    /// attributes.
    auto by_kind = [](const Element& item) { return item.kind.starts_with("bpmn:"); };
    auto line_by_kind = [&](const Relationship& r) {
        return r.kind
            && library_named(model.libraries, relationship_kind_root(model.kinds, *r.kind))
                   .starts_with("bpmn:");
    };
    /// The properties written as attributes of an element or line (`line`) written as `xml_type`,
    /// after the attributes the export wrote itself (`said`, from its id, name, kind and facts),
    /// and no attribute twice:
    /// - none the export writes itself (library::bpmn_export_writes), in either spelling;
    /// - a special `bpmn.<name>` only where the export writes it back (library::bpmn_written_back:
    ///   a send task's `bpmn.messageRef` is its attribute, a message flow's is read);
    /// - of `bpmn.<name>` and `bpmn.attr.<name>` (from a model lowering did not check), the first;
    /// - on a kind of the bpmn library (`facts_say`), none its kind and facts say is theirs. On
    ///   another kind, which has no such facts, a kept one goes back out as it was.
    /// Lowering reports what is not written.
    auto attrs = [&](const Properties& props, std::string_view xml_type, std::string_view said,
                     bool facts_say, bool line) {
        using library::BpmnExportWrites;
        std::string out;
        for (const auto& [k, v] : props) {
            if (!k.starts_with("bpmn.") || k.starts_with("bpmn.xmlns.")) {
                continue;
            }
            const bool kept = k.starts_with("bpmn.attr.");
            std::string_view name = std::string_view(k).substr(kept ? 10 : 5);
            const auto writes = library::bpmn_export_writes(xml_type, line, name);
            if (writes == BpmnExportWrites::Itself
                || (kept && writes == BpmnExportWrites::FromProperty)) {
                continue;
            }
            // A ref read on some types only is, on the others, the attribute it was read from.
            if (!kept && is_special(k) && !library::bpmn_written_back(xml_type, line, name)) {
                continue;
            }
            // Of both spellings (from a model lowering did not check), `bpmn.<name>` wins.
            if (kept && library::bpmn_written_back(xml_type, line, name)
                && prop(props, "bpmn." + std::string(name))) {
                continue;
            }
            if ((facts_say || !kept) && library::bpmn_fact_attribute(xml_type, name)) {
                continue;
            }
            const std::string attribute = " " + std::string(name) + "=\"";
            if (said.find(attribute) != std::string_view::npos
                || out.find(attribute) != std::string::npos) {
                continue;
            }
            out += attribute + escape_attr(v) + "\"";
        }
        return out;
    };
    /// An association's `towards`, as its associationDirection.
    auto towards = [&](const Relationship& r) -> std::string {
        auto value = fact(r.facts, "towards");
        if (value == "target") {
            return " associationDirection=\"One\"";
        }
        if (value == "both") {
            return " associationDirection=\"Both\"";
        }
        return "";
    };
    auto common = [&](const Properties& props) -> std::string {
        const std::string* ext = prop(props, "bpmn.extensions");
        return truthy(ext) ? "<bpmn:extensionElements>" + *ext + "</bpmn:extensionElements>" : "";
    };

    std::vector<std::string> categories;
    /// The global tasks written for call activities, by id: each is written once.
    std::map<std::string, std::string_view, std::less<>> globals;
    /// A multi-instance pool's participantMultiplicity: the bounds it was read with, else 2..2.
    auto multiplicity = [&](const Element& pool) {
        std::string min = "2", max = "2";
        if (const std::string* m = prop(pool.properties, "bpmn.multiplicity"); truthy(m)) {
            auto dots = m->find("..");
            min = m->substr(0, dots);
            max = dots == std::string::npos ? "" : m->substr(dots + 2);
        }
        return "<bpmn:participantMultiplicity"
            + (min.empty() ? "" : " minimum=\"" + escape_attr(min) + "\"")
            + (max.empty() ? "" : " maximum=\"" + escape_attr(max) + "\"") + "/>";
    };
    /// Each group's category and the category value it shows; its members name the value in their
    /// categoryValueRef.
    std::map<ElementId, std::pair<std::string, std::string>, std::less<>> group_value;
    for (const Element* e : elements) {
        if (type_at(e->id) != "group") {
            continue;
        }
        // The category is declared here, not where the group is written: a group the process does
        // not list (one inside a task) still declares the value its members name.
        std::string value = fresh(xid(e->id) + "_value");
        std::string category = fresh(xid(e->id) + "_category");
        categories.push_back("<bpmn:category id=\"" + category + "\"><bpmn:categoryValue id=\""
            + value + "\" value=\"" + escape_attr(e->name) + "\"/></bpmn:category>");
        group_value[e->id] = { std::move(category), std::move(value) };
    }
    /// `<bpmn:categoryValueRef>`s for the groups a flow element is `in`.
    auto category_refs = [&](const std::vector<ElementId>& member_of) {
        std::string out;
        for (const auto& g : member_of) {
            if (auto it = group_value.find(g); it != group_value.end()) {
                out += "<bpmn:categoryValueRef>" + it->second.second + "</bpmn:categoryValueRef>";
            }
        }
        return out;
    };
    /// Root-level elements (messages, data stores) and process inputs/outputs, written apart.
    std::vector<std::string> roots;
    std::map<OptId, std::vector<std::string>> io;
    std::map<OptId, std::vector<std::string>> data_objects;
    /// A process's or a sub-process's properties (a data object read as one), by container.
    std::map<OptId, std::vector<std::string>> process_properties;
    /// A sub-process's ioSpecification and properties, which its contents work out and it writes
    /// first.
    std::map<ElementId, std::string, std::less<>> activity_heads;

    /// How a relationship is written, and where.
    auto flow_kind = [&](const Relationship& r) -> std::string {
        // Only an association is drawn to a flow (lowering warns about another kind).
        if (r.source.relationship || r.target.relationship) {
            return "association";
        }
        std::string s = type_at(r.source.element);
        std::string d = type_at(r.target.element);
        // A process property is data too, which BPMN does not draw.
        auto reads_as_data
            = [](std::string_view t) { return t.starts_with("data") || t == "property"; };
        // The bpmn library's kinds say which flow a line is.
        if (r.kind) {
            std::string kind
                = library_named(model.libraries, relationship_kind_root(model.kinds, *r.kind));
            if (kind == "bpmn:messageflow") {
                return "messageFlow";
            }
            if (kind == "bpmn:association") {
                return "association";
            }
            if (kind == "bpmn:conversationlink") {
                return "conversationLink";
            }
            if (kind == "bpmn:dataassociation") {
                return reads_as_data(s) ? "dataInputAssociation" : "dataOutputAssociation";
            }
        }
        if (s == "textAnnotation" || d == "textAnnotation" || s == "group" || d == "group") {
            return "association";
        }
        if (reads_as_data(s) && is_flow_node(d)) {
            return "dataInputAssociation";
        }
        if (is_flow_node(s) && reads_as_data(d)) {
            return "dataOutputAssociation";
        }
        if (pool_of(r.source.element) != pool_of(r.target.element) || s == "participant"
            || d == "participant") {
            return "messageFlow";
        }
        return "sequenceFlow";
    };
    std::map<RelationshipId, std::string, std::less<>> kinds;
    for (const Relationship* r : relationships) {
        kinds[r->id] = flow_kind(*r);
    }

    auto event_definitions_xml = [&](const Element& e) {
        struct Def {
            std::string name;
            std::optional<std::string> id;
        };
        std::vector<Def> defs;
        // `trigger multiple` combines the triggers its `bpmn.triggers` lists (a message and a
        // signal when it does not say).
        std::vector<std::string> triggers;
        if (auto trigger = fact(e.facts, "trigger");
            trigger == "multiple" || trigger == "parallelmultiple") {
            const std::string* listed = prop(e.properties, "bpmn.triggers");
            for (auto& t : split_on(truthy(listed) ? *listed : "message,signal", ',')) {
                if (!t.empty()) {
                    triggers.push_back(std::move(t));
                }
            }
        } else if (trigger && *trigger != "none") {
            triggers.emplace_back(*trigger);
        }
        const std::string* ids_text = prop(e.properties, "bpmn.definitionIds");
        const std::vector<std::string> ids
            = ids_text ? split_on(*ids_text, ',') : std::vector<std::string>();
        for (std::size_t i = 0; i < triggers.size(); ++i) {
            if (auto element = library::bpmn_definition_element(triggers[i])) {
                defs.push_back({ std::string(*element),
                    i < ids.size() && !ids[i].empty() ? std::optional(ids[i]) : std::nullopt });
            }
        }
        std::string out;
        for (const auto& [name, id] : defs) {
            std::string id_attr
                = " id=\"" + escape_attr(id ? *id : fresh(xid(e.id) + "_" + name)) + "\"";
            std::string refs;
            for (const auto& [k, prefix] :
                std::vector<std::pair<std::string, std::string>> { { "messageRef", "message" },
                    { "signalRef", "signal" }, { "errorRef", "error" },
                    { "escalationRef", "escalation" }, { "activityRef", "compensate" } }) {
                const std::string* v = prop(e.properties, "bpmn." + k);
                if (truthy(v) && name.starts_with(prefix)) {
                    refs += " " + k + "=\"" + escape_attr(*v) + "\"";
                }
            }
            std::string link;
            if (const std::string* l = prop(e.properties, "bpmn.link");
                name == "linkEventDefinition" && truthy(l)) {
                link = " name=\"" + escape_attr(*l) + "\"";
            }
            std::string inner;
            if (const std::string* timer = prop(e.properties, "bpmn.timer");
                name == "timerEventDefinition" && truthy(timer)) {
                for (const auto& part : split_on(*timer, ';')) {
                    auto eq = part.find('=');
                    std::string k = part.substr(0, eq);
                    std::string v = eq == std::string::npos ? "" : part.substr(eq + 1);
                    if (!k.empty()) {
                        inner += "<bpmn:" + k + " xsi:type=\"bpmn:tFormalExpression\">"
                            + escape_text(v) + "</bpmn:" + k + ">";
                    }
                }
            }
            if (name == "conditionalEventDefinition") {
                const std::string* c = prop(e.properties, "bpmn.condition");
                inner = "<bpmn:condition xsi:type=\"bpmn:tFormalExpression\">"
                    + escape_text(c ? *c : "") + "</bpmn:condition>";
            }
            out += inner.empty()
                ? "<bpmn:" + name + id_attr + refs + link + "/>"
                : "<bpmn:" + name + id_attr + refs + link + ">" + inner + "</bpmn:" + name + ">";
        }
        return out;
    };

    std::function<std::string(const OptId&)> contents;

    auto node_xml = [&](const Element& e) -> std::string {
        std::string t = type_at(e.id);
        std::string id = xid(e.id);
        std::string name = e.name.empty() ? "" : " name=\"" + escape_attr(e.name) + "\"";
        std::string doc = e.description && !e.description->empty()
            ? "<bpmn:documentation>" + escape_text(*e.description) + "</bpmn:documentation>"
            : "";
        std::string extra, head;
        // A boundary event is attached to its `on`; xid writes "undefined" for an id the model
        // lacks.
        if (t == "boundaryEvent" && e.on) {
            head += " attachedToRef=\"" + escape_attr(xid(*e.on)) + "\"";
        }
        if (t.ends_with("Gateway") || is_flow_node(t)) {
            for (const Relationship* r : relationships) {
                if (r->source.element == e.id && kinds[r->id] == "sequenceFlow"
                    && fact_is(r->facts, "default", "true")) {
                    head += " default=\"" + rel_ids[r->id] + "\"";
                    break;
                }
            }
        }
        if (t == "textAnnotation") {
            const std::string opening = " id=\"" + id + "\"";
            return "<bpmn:textAnnotation" + opening
                + attrs(e.properties, t, opening, by_kind(e), false) + ">" + doc
                + common(e.properties) + "<bpmn:text>" + escape_text(e.name)
                + "</bpmn:text></bpmn:textAnnotation>";
        }
        if (t == "group") {
            const std::string& value = group_value.at(e.id).second;
            const std::string opening = " id=\"" + id + "\" categoryValueRef=\"" + value + "\"";
            return "<bpmn:group" + opening + attrs(e.properties, t, opening, by_kind(e), false)
                + ">" + doc + common(e.properties) + "</bpmn:group>";
        }
        if (t == "dataObjectReference") {
            const std::string* r = prop(e.properties, "bpmn.dataObjectRef");
            std::string ref = r ? *r : fresh(id + "_object");
            std::string collection
                = fact_is(e.facts, "collection", "true") ? " isCollection=\"true\"" : "";
            data_objects[container_of(e.id)].push_back(
                "<bpmn:dataObject id=\"" + escape_attr(ref) + "\"" + collection + "/>");
            head += " dataObjectRef=\"" + escape_attr(ref) + "\"";
        }
        if ((t == "dataObject" || t == "dataInput" || t == "dataOutput")
            && fact_is(e.facts, "collection", "true")) {
            head += " isCollection=\"true\"";
        }
        if (auto state = fact(e.facts, "state"); state
            && (t == "dataObjectReference" || t == "dataInput" || t == "dataOutput"
                || t == "property")) {
            extra += "<bpmn:dataState name=\"" + escape_attr(*state) + "\"/>";
        }
        if (t.ends_with("Event")) {
            if (fact_is(e.facts, "trigger", "parallelmultiple")) {
                head += " parallelMultiple=\"true\"";
            }
            if (fact_is(e.facts, "interrupting", "false")) {
                if (t == "startEvent") {
                    head += " isInterrupting=\"false\"";
                }
                if (t == "boundaryEvent") {
                    head += " cancelActivity=\"false\"";
                }
            }
            extra += event_definitions_xml(e);
        }
        if (t == "receiveTask" && fact_is(e.facts, "instantiate", "true")) {
            head += " instantiate=\"true\"";
        }
        if (t == "eventBasedGateway") {
            if (fact_is(e.facts, "instantiate", "true")) {
                head += " instantiate=\"true\"";
            }
            if (fact_is(e.facts, "parallel", "true")) {
                head += " eventGatewayType=\"Parallel\"";
            }
        }
        std::optional<std::string_view> loop = fact(e.facts, "loop");
        if (is_choreography_type(t)) {
            // A choreography activity says its loop as an attribute, and lists its participants.
            if (auto loop_type = loop ? library::bpmn_loop_type_for_loop(*loop) : std::nullopt) {
                head += " loopType=\"" + std::string(*loop_type) + "\"";
            }
            if (auto initiator = fact(e.facts, "initiator")) {
                head += " initiatingParticipantRef=\"" + escape_attr(xid(*initiator)) + "\"";
            }
            if (const Fact* participants = find_fact(e.facts, "party")) {
                for (const auto& p : participants->values) {
                    extra
                        += "<bpmn:participantRef>" + escape_text(xid(p)) + "</bpmn:participantRef>";
                }
            }
        } else if (is_task(t) || is_subprocess(t)) {
            // Only an activity has a loop and is for compensation.
            if (fact_is(e.facts, "compensation", "true")) {
                head += " isForCompensation=\"true\"";
            }
            if (loop == "standard") {
                extra += "<bpmn:standardLoopCharacteristics/>";
            } else if (loop == "parallel" || loop == "sequential") {
                extra += std::string("<bpmn:multiInstanceLoopCharacteristics")
                    + (loop == "sequential" ? " isSequential=\"true\"" : "") + "/>";
            }
        }
        if (t == "callActivity") {
            // What it calls: the element it was read with, and a global task when it says `calls`,
            // written once beside the processes, under a fresh id if another element took that one.
            const std::string* called = prop(e.properties, "bpmn.calledElement");
            std::optional<std::string> ref = truthy(called) ? std::optional(*called) : std::nullopt;
            auto calls = fact(e.facts, "calls");
            if (auto global = calls ? library::bpmn_global_for_calls(*calls) : std::nullopt) {
                auto it = ref ? globals.find(*ref) : globals.end();
                if (it == globals.end() || it->second != *global) {
                    if (!ref || taken.count(*ref)) {
                        ref = fresh(id + "_called");
                    }
                    taken.insert(*ref);
                    globals.emplace(*ref, *global);
                    roots.push_back(
                        "<bpmn:" + std::string(*global) + " id=\"" + escape_attr(*ref) + "\"/>");
                }
            }
            if (ref) {
                head += " calledElement=\"" + escape_attr(*ref) + "\"";
            }
        }
        if (const std::string* script = prop(e.properties, "bpmn.script")) {
            extra += "<bpmn:script>" + escape_text(*script) + "</bpmn:script>";
        }
        if (bpmn_kind(e) == "eventsubprocess") {
            head += " triggeredByEvent=\"true\"";
        }
        // Data associations live inside their activity.
        for (const Relationship* r : relationships) {
            const std::string& k = kinds[r->id];
            const bool in = k == "dataInputAssociation" && r->target.element == e.id;
            if (!in && !(k == "dataOutputAssociation" && r->source.element == e.id)) {
                continue;
            }
            const std::string opening = " id=\"" + rel_ids[r->id] + "\"";
            const std::string end = in ? "sourceRef" : "targetRef";
            extra += "<bpmn:" + k + opening
                + attrs(r->properties, k, opening, line_by_kind(*r), true) + "><bpmn:" + end + ">"
                + xid(in ? r->source.element : r->target.element) + "</bpmn:" + end + "></bpmn:" + k
                + ">";
        }
        std::string incoming, outgoing;
        for (const Relationship* r : relationships) {
            if (kinds[r->id] == "sequenceFlow" && r->target.element == e.id) {
                incoming += "<bpmn:incoming>" + rel_ids[r->id] + "</bpmn:incoming>";
            }
        }
        for (const Relationship* r : relationships) {
            if (kinds[r->id] == "sequenceFlow" && r->source.element == e.id) {
                outgoing += "<bpmn:outgoing>" + rel_ids[r->id] + "</bpmn:outgoing>";
            }
        }
        std::string body = is_container_type(t) ? contents(e.id) : "";
        // A sub-process's ioSpecification and properties come before its data associations.
        std::string own_properties;
        // node_xml writes each element once, so its head is moved out.
        if (auto it = activity_heads.find(e.id); it != activity_heads.end()) {
            own_properties = std::move(it->second);
        }
        const std::string opening = " id=\"" + id + "\"" + name + head;
        return "<bpmn:" + t + opening + attrs(e.properties, t, opening, by_kind(e), false) + ">"
            + doc + common(e.properties) + (takes_category(t) ? category_refs(e.member_of) : "")
            + (is_flow_node(t) ? incoming + outgoing : "") + own_properties + extra + body
            + "</bpmn:" + t + ">";
    };

    /// Lanes under a pool (or a process without pools), with the flow nodes in each.
    std::function<std::string(const OptId&)> lane_set = [&](const OptId& parent) -> std::string {
        std::vector<const Element*> lanes;
        for (const Element* e : kids_of(parent)) {
            if (type_at(e->id) == "lane") {
                lanes.push_back(e);
            }
        }
        if (lanes.empty()) {
            return "";
        }
        // A lane lists the flow nodes `in` it and in its child lanes (and those a file written
        // before membership nests in it).
        std::function<void(const ElementId&, std::vector<std::string>&)> nodes_in
            = [&](const ElementId& lane, std::vector<std::string>& out) {
                  for (const Element* e : elements) {
                      // Only a node of the lane's own process: a lane of another pool cannot list
                      // it.
                      if (std::ranges::find(e->member_of, lane) != e->member_of.end()
                          && is_flow_node(type_at(e->id)) && e->parent == container_of(e->id)
                          && container_of(e->id) == container_of(lane)) {
                          out.push_back(xid(e->id));
                      }
                  }
                  for (const Element* e : kids_of(lane)) {
                      std::string t = type_at(e->id);
                      if (t == "lane") {
                          nodes_in(e->id, out);
                      } else if (is_flow_node(t)) {
                          out.push_back(xid(e->id));
                      }
                  }
              };
        auto it = parent ? xml_id.find(*parent) : xml_id.find(std::string_view());
        std::string out = "<bpmn:laneSet id=\""
            + fresh("LaneSet_" + (it == xml_id.end() ? std::string("process") : it->second))
            + "\">";
        for (const Element* l : lanes) {
            std::string sub = lane_set(l->id);
            out += "<bpmn:lane id=\"" + xid(l->id) + "\""
                + (l->name.empty() ? "" : " name=\"" + escape_attr(l->name) + "\"") + ">";
            std::vector<std::string> nodes;
            nodes_in(l->id, nodes);
            // A node `in` a lane and in its child lane is listed once.
            std::set<std::string_view> listed;
            for (const auto& n : nodes) {
                if (listed.insert(n).second) {
                    out += "<bpmn:flowNodeRef>" + n + "</bpmn:flowNodeRef>";
                }
            }
            if (!sub.empty()) {
                if (auto at = sub.find("<bpmn:laneSet"); at != std::string::npos) {
                    sub.replace(at, 13, "<bpmn:childLaneSet");
                }
                if (sub.ends_with("</bpmn:laneSet>")) {
                    sub.replace(sub.size() - 15, 15, "</bpmn:childLaneSet>");
                }
                out += sub;
            }
            out += "</bpmn:lane>";
        }
        return out + "</bpmn:laneSet>";
    };

    /// Flow elements of a process (pool) or sub-process: nodes, lanes skipped through, flows.
    contents = [&](const OptId& container) -> std::string {
        std::string out;
        std::function<void(const OptId&)> walk = [&](const OptId& parent) {
            for (const Element* e : kids_of(parent)) {
                std::string t = type_at(e->id);
                if (t == "lane") {
                    walk(e->id);
                    continue;
                }
                if (t == "participant") {
                    continue;
                }
                if (t == "message" || t == "dataStore") {
                    roots.push_back(node_xml(*e));
                } else if (t == "dataInput" || t == "dataOutput") {
                    std::string xml = node_xml(*e);
                    io[container].push_back(std::move(xml));
                } else if (t == "property") {
                    std::string xml = node_xml(*e);
                    process_properties[container].push_back(std::move(xml));
                } else {
                    out += node_xml(*e);
                }
            }
        };
        walk(container);
        for (const Relationship* r : relationships) {
            const std::string& k = kinds[r->id];
            if (k != "sequenceFlow" && k != "association") {
                continue;
            }
            const ElementId from = anchor(r->source), to = anchor(r->target);
            if (container_of(from) != container) {
                continue;
            }
            if (k == "association" && pool_of(from) != pool_of(to)) {
                continue;
            }
            std::string name
                = r->label && !r->label->empty() ? " name=\"" + escape_attr(*r->label) + "\"" : "";
            std::string ends = " sourceRef=\"" + end_ref(r->source) + "\" targetRef=\""
                + end_ref(r->target) + "\"";
            auto cond = k == "sequenceFlow" ? fact(r->facts, "condition") : std::nullopt;
            const std::string direction = k == "association" ? towards(*r) : "";
            const std::string opening = " id=\"" + rel_ids[r->id] + "\"" + name + ends + direction;
            std::string open = "<bpmn:" + k + opening
                + attrs(r->properties, k, opening, line_by_kind(*r), true) + ">"
                + common(r->properties) + (k == "sequenceFlow" ? category_refs(r->member_of) : "");
            out += cond ? open + "<bpmn:conditionExpression xsi:type=\"bpmn:tFormalExpression\">"
                    + escape_text(*cond) + "</bpmn:conditionExpression></bpmn:" + k + ">"
                        : open + "</bpmn:" + k + ">";
        }
        std::string lanes
            = !container || type_at(*container) == "participant" ? lane_set(container) : "";
        std::string spec;
        if (auto it = io.find(container); it != io.end() && !it->second.empty()) {
            spec = "<bpmn:ioSpecification id=\"" + fresh("IoSpecification") + "\">";
            for (const auto& x : it->second) {
                spec += x;
            }
            std::string input = fresh("InputSet");
            std::string output = fresh("OutputSet");
            spec += "<bpmn:inputSet id=\"" + input + "\"/><bpmn:outputSet id=\"" + output
                + "\"/></bpmn:ioSpecification>";
        }
        std::string objects;
        if (auto it = data_objects.find(container); it != data_objects.end()) {
            for (const auto& x : it->second) {
                objects += x;
            }
        }
        // Its properties follow its ioSpecification. A sub-process writes both before its data
        // associations, so they are kept for it.
        std::string own_properties;
        if (auto it = process_properties.find(container); it != process_properties.end()) {
            for (const auto& x : it->second) {
                own_properties += x;
            }
        }
        if (container && type_at(*container) != "participant") {
            activity_heads[*container] = spec + own_properties;
            return lanes + objects + out;
        }
        return spec + own_properties + lanes + objects + out;
    };

    // Processes: one per pool, and one for elements outside any pool.
    std::vector<std::string> processes;
    std::map<ElementId, std::string, std::less<>> process_ids;
    for (const Element* pool : pools) {
        const std::string* ref = prop(pool->properties, "bpmn.processRef");
        bool has_content = !kids_of(pool->id).empty() || truthy(ref);
        if (!has_content) {
            continue;
        }
        std::string id = ref ? *ref : fresh("Process_" + xid(pool->id));
        taken.insert(id);
        process_ids[pool->id] = id;
    }
    std::size_t loose = 0;
    for (const Element* e : kids_of(std::nullopt)) {
        if (type_at(e->id) != "participant") {
            ++loose;
        }
    }
    for (const Element* pool : pools) {
        auto it = process_ids.find(pool->id);
        if (it == process_ids.end() || it->second.empty()) {
            continue;
        }
        std::string body = contents(pool->id);
        const std::string* name = prop(pool->properties, "bpmn.processName");
        const std::string* exec = prop(pool->properties, "bpmn.isExecutable");
        processes.push_back("<bpmn:process id=\"" + escape_attr(it->second) + "\""
            + (truthy(name) ? " name=\"" + escape_attr(*name) + "\"" : "") + " isExecutable=\""
            + (exec ? *exec : "false") + "\">" + body + "</bpmn:process>");
    }
    std::optional<std::string> loose_process;
    if (loose > 0 || pools.empty()) {
        loose_process = fresh("Process_1");
        std::string body = contents(std::nullopt);
        processes.insert(processes.begin(),
            "<bpmn:process id=\"" + *loose_process + "\" isExecutable=\"false\">" + body
                + "</bpmn:process>");
    }

    // The collaboration: participants and message flows (and associations across pools).
    std::string collaboration;
    std::optional<std::string> collaboration_id;
    if (!pools.empty()) {
        collaboration_id = fresh("Collaboration_1");
    }
    if (collaboration_id) {
        collaboration = "<bpmn:collaboration id=\"" + *collaboration_id + "\">";
        for (const Element* p : pools) {
            auto it = process_ids.find(p->id);
            std::string ref = it == process_ids.end() ? "" : it->second;
            const std::string opening = " id=\"" + xid(p->id) + "\""
                + (p->name.empty() ? "" : " name=\"" + escape_attr(p->name) + "\"")
                + (ref.empty() ? "" : " processRef=\"" + escape_attr(ref) + "\"");
            collaboration += "<bpmn:participant" + opening
                + attrs(p->properties, "participant", opening, by_kind(*p), false) + ">"
                + (p->description && !p->description->empty() ? "<bpmn:documentation>"
                            + escape_text(*p->description) + "</bpmn:documentation>"
                                                              : "")
                + common(p->properties)
                + (fact_is(p->facts, "multiple", "true") ? multiplicity(*p) : "")
                + "</bpmn:participant>";
        }
        for (const Relationship* r : relationships) {
            const std::string& k = kinds[r->id];
            if (!(k == "messageFlow" || k == "conversationLink"
                    || (k == "association"
                        && pool_of(anchor(r->source)) != pool_of(anchor(r->target))))) {
                continue;
            }
            // The message a message flow carries: the drawn one it names, else the one it was read
            // with.
            std::string message;
            if (k == "messageFlow") {
                if (auto m = fact(r->facts, "message")) {
                    message = " messageRef=\"" + escape_attr(xid(*m)) + "\"";
                } else if (const std::string* ref = prop(r->properties, "bpmn.messageRef");
                    truthy(ref)) {
                    message = " messageRef=\"" + escape_attr(*ref) + "\"";
                }
            }
            const std::string opening = " id=\"" + rel_ids[r->id] + "\""
                + (r->label && !r->label->empty() ? " name=\"" + escape_attr(*r->label) + "\"" : "")
                + " sourceRef=\"" + end_ref(r->source) + "\" targetRef=\"" + end_ref(r->target)
                + "\"" + message + (k == "association" ? towards(*r) : "");
            collaboration += "<bpmn:" + k + opening
                + attrs(r->properties, k, opening, line_by_kind(*r), true) + ">"
                + common(r->properties) + "</bpmn:" + k + ">";
        }
        collaboration += "</bpmn:collaboration>";
    }

    // Diagram interchange, one diagram per page.
    std::vector<std::string> diagrams;
    for (std::size_t i = 0; i < pages.size(); ++i) {
        const BpmnPage& page = pages[i];
        std::vector<ElementId> ids;
        for (const auto& id : page.nodes.keys()) {
            if (model.elements.contains(id)) {
                ids.push_back(id);
            }
        }
        // A page showing only the inside of one sub-process is that sub-process's plane.
        std::vector<OptId> inside;
        for (const auto& id : ids) {
            inside.push_back(container_of(id));
        }
        OptId sub;
        if (!inside.empty()) {
            bool all = true;
            for (const auto& c : inside) {
                if (!c || c != inside[0] || !is_container_type(type_at(*c))) {
                    all = false;
                    break;
                }
            }
            if (all && !page.nodes.contains(*inside[0])) {
                sub = inside[0];
            }
        }
        std::string plane = sub ? xid(*sub)
            : collaboration_id  ? *collaboration_id
            : loose_process     ? *loose_process
                                : "Process_1";
        std::string shapes;
        for (const auto& id : ids) {
            const Element& e = *model.elements.find(id);
            std::string t = type_at(id);
            // A process property is not drawn in BPMN.
            if (t == "property") {
                continue;
            }
            const Box& box = *page.nodes.find(id);
            std::string flags;
            // A style key, inline or from a style block over its kinds (`kind vpool = bpmn:pool {
            // horizontal 1 }`).
            auto style_key = [&](std::string_view key) -> std::optional<std::string> {
                if (const std::string* v = e.style ? e.style->find(key) : nullptr) {
                    return *v;
                }
                const Style from_rules = rule_style(model.styles, e,
                    kind_style(model.kinds, e, std::optional<KindArt>()),
                    rules.lineage(written.elements.find(id)->kind));
                if (const std::string* v = from_rules.find(key)) {
                    return *v;
                }
                return std::nullopt;
            };
            if (t == "participant" || t == "lane") {
                // Its name runs down the side (draw.io's horizontal=0) unless a style says
                // horizontal 1: bpmn:pool and bpmn:lane draw it so by default.
                bool horizontal = style_key("horizontal") != "1";
                // A lane the layout placed is horizontal when its name runs down its side.
                if (auto lane = page.lanes.find(id); lane != page.lanes.end()) {
                    horizontal = lane->second;
                }
                flags += std::string(" isHorizontal=\"") + (horizontal ? "true" : "false") + "\"";
            }
            if (is_container_type(t) || t == "callActivity") {
                bool expanded = false;
                for (const auto& c : ids) {
                    const Element* ce = model.elements.find(c);
                    if (ce && ce->parent == id) {
                        expanded = true;
                        break;
                    }
                }
                flags += std::string(" isExpanded=\"") + (expanded ? "true" : "false") + "\"";
            }
            if (t == "exclusiveGateway") {
                // bpmn:exclusive draws its X unless its style says `gatewayMarker false`.
                flags += std::string(" isMarkerVisible=\"")
                    + (style_key("gatewayMarker") == "0" ? "false" : "true") + "\"";
            }
            auto bounds = [&](double x, double y, double width, double height) {
                return "<dc:Bounds x=\"" + coordinate_string(x) + "\" y=\"" + coordinate_string(y)
                    + "\" width=\"" + coordinate_string(width) + "\" height=\""
                    + coordinate_string(height) + "\"/>";
            };
            shapes += "<bpmndi:BPMNShape id=\"" + xid(id) + "_di\" bpmnElement=\"" + xid(id) + "\""
                + flags + ">" + bounds(box.x, box.y, box.width, box.height) + "</bpmndi:BPMNShape>";
            if (is_choreography_type(t)) {
                if (const Fact* parties = find_fact(e.facts, "party")) {
                    // Its participant bands, as the library draws them: the first party at the top
                    // and the second at the bottom, each 18 of its 80 units high; others in the
                    // middle.
                    const auto initiator = fact(e.facts, "initiator");
                    const double band = js_round(box.height * 18 / 80 * 100) / 100;
                    const std::size_t middles
                        = parties->values.size() > 2 ? parties->values.size() - 2 : 0;
                    for (std::size_t p = 0; p < parties->values.size(); ++p) {
                        const std::string& party = parties->values[p];
                        const std::string_view where = p == 0 ? "top"
                            : p == 1                          ? "bottom"
                                                              : "middle";
                        double y = p == 0 ? box.y : box.y + box.height - band;
                        if (p >= 2) {
                            // The middle bands share what is left between the two, evenly.
                            const double slot
                                = (box.height - 2 * band) / static_cast<double>(middles);
                            y = box.y + band + slot * static_cast<double>(p - 2)
                                + (slot - band) / 2;
                        }
                        const std::string band_id = fresh(xid(id) + "_band_" + xid(party));
                        shapes += "<bpmndi:BPMNShape id=\"" + escape_attr(band_id)
                            + "\" bpmnElement=\"" + escape_attr(xid(party))
                            + "\" choreographyActivityShape=\"" + escape_attr(xid(id))
                            + "_di\" participantBandKind=\"" + std::string(where)
                            + (initiator == party ? "_initiating" : "_non_initiating")
                            + "\" isMessageVisible=\"false\">" + bounds(box.x, y, box.width, band)
                            + "</bpmndi:BPMNShape>";
                    }
                }
            }
        }
        std::string edges;
        for (const auto& id : page.edges.keys()) {
            const EdgeRoute* route = page.edges.find(id);
            auto it = rel_ids.find(id);
            if (it == rel_ids.end()) {
                continue;
            }
            // A line to a process property, which has no shape, has no edge either.
            if (const Relationship* r = model.relationships.find(id); r
                && (type_at(r->source.element) == "property"
                    || type_at(r->target.element) == "property")) {
                continue;
            }
            edges += "<bpmndi:BPMNEdge id=\"" + it->second + "_di\" bpmnElement=\"" + it->second
                + "\">";
            for (const auto& p : route->points) {
                edges += "<di:waypoint x=\"" + coordinate_string(p.x) + "\" y=\""
                    + coordinate_string(p.y) + "\"/>";
            }
            edges += "</bpmndi:BPMNEdge>";
        }
        std::string n = std::to_string(i + 1);
        diagrams.push_back("<bpmndi:BPMNDiagram id=\"BPMNDiagram_" + n + "\" name=\""
            + escape_attr(page.view) + "\"><bpmndi:BPMNPlane id=\"BPMNPlane_" + n
            + "\" bpmnElement=\"" + escape_attr(plane) + "\">" + shapes + edges
            + "</bpmndi:BPMNPlane></bpmndi:BPMNDiagram>");
    }

    std::string extra_ns;
    for (const auto& [p, uri] : xmlns) {
        if (p != "bpmn" && p != "bpmndi" && p != "dc" && p != "di" && p != "xsi") {
            extra_ns += " xmlns:" + p + "=\"" + escape_attr(uri) + "\"";
        }
    }
    std::vector<std::string> lines { "<?xml version=\"1.0\" encoding=\"UTF-8\"?>",
        std::string("<bpmn:definitions xmlns:bpmn=\"") + kBpmnNs + "\" xmlns:bpmndi=\"" + kBpmndiNs
            + "\" xmlns:dc=\"" + kDcNs + "\" xmlns:di=\"" + kDiNs
            + "\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"" + extra_ns
            + " id=\"Definitions_1\" targetNamespace=\"http://bpmn.io/schema/bpmn\" "
              "exporter=\"DiaDraw\" "
              "exporterVersion=\""
            + dd_version() + "\">" };
    for (auto& c : categories) {
        lines.push_back(std::move(c));
    }
    for (auto& r : roots) {
        lines.push_back(std::move(r));
    }
    lines.push_back(collaboration);
    for (auto& p : processes) {
        lines.push_back(std::move(p));
    }
    for (auto& d : diagrams) {
        lines.push_back(std::move(d));
    }
    lines.emplace_back("</bpmn:definitions>");
    std::string out;
    for (const auto& line : lines) {
        if (line.empty()) {
            continue;
        }
        if (!out.empty()) {
            out += "\n";
        }
        out += line;
    }
    return out;
}

std::vector<BpmnPage> fixed_pages(const Model& model)
{
    std::vector<BpmnPage> pages;
    PagePins pins(model);
    for (const View& view : model.views) {
        BpmnPage page;
        page.view = view.id;
        const std::vector<LayoutHint> placed = pins.to_page(view);
        for (const auto& h : placed) {
            if (const auto* pin = std::get_if<PinAtHint>(&h)) {
                page.nodes.set(pin->element,
                    Box { pin->x, pin->y, pin->width.value_or(0), pin->height.value_or(0) });
            }
        }
        auto at = [](const Box& b, const Point& p) {
            return Point { js_round((b.x + b.width * p.x) * 100) / 100,
                js_round((b.y + b.height * p.y) * 100) / 100 };
        };
        // A line on a line ends at the middle of that line's route, so lines between elements go
        // first.
        for (const bool on_lines : { false, true }) {
            for (const auto& h : view.hints) {
                const auto* route = std::get_if<RouteHint>(&h);
                if (!route) {
                    continue;
                }
                const Relationship* r = model.relationships.find(route->relationship);
                if (!r || (r->source.relationship || r->target.relationship) != on_lines) {
                    continue;
                }
                // Where an end is: a box, or the middle of a line routed already.
                auto end = [&](const Endpoint& e,
                               const std::optional<Point>& relative) -> std::optional<Point> {
                    if (e.relationship) {
                        const EdgeRoute* other = page.edges.find(*e.relationship);
                        if (!other || other->points.empty()) {
                            return std::nullopt;
                        }
                        const Box mid = label_at(other->points, Size { 0, 0 }, LabelAnchor { });
                        return Point { js_round(mid.x * 100) / 100, js_round(mid.y * 100) / 100 };
                    }
                    const Box* box = page.nodes.find(e.element);
                    if (!box) {
                        return std::nullopt;
                    }
                    return relative ? at(*box, *relative) : box->center();
                };
                auto from = end(r->source, route->exit);
                auto to = end(r->target, route->entry);
                if (!from || !to) {
                    continue;
                }
                EdgeRoute edge;
                edge.points.push_back(*from);
                for (const auto& p : route->points) {
                    edge.points.push_back({ p.x, p.y });
                }
                edge.points.push_back(*to);
                page.edges.set(route->relationship, std::move(edge));
            }
        }
        if (!page.nodes.empty()) {
            pages.push_back(std::move(page));
        }
    }
    return pages;
}

} // namespace dd::io
