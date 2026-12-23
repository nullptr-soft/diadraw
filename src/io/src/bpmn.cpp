// Port of packages/import/src/bpmn/import.ts.

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "bpmn_model.hpp"
#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/library/builtin.hpp"

namespace dd::io {

using namespace bpmn;

namespace {

    struct DiShape {
        Box bounds;
        std::optional<bool> expanded;
        std::optional<bool> horizontal;
        std::optional<bool> marker_visible;
    };

    /// A string-keyed map in insertion order where setting a key again keeps its place (a JS Map).
    template <class V> struct LinkedMap {
        std::vector<std::pair<std::string, V>> items;
        std::map<std::string, std::size_t, std::less<>> index;

        void set(const std::string& key, V value)
        {
            auto it = index.find(key);
            if (it != index.end()) {
                items[it->second].second = std::move(value);
                return;
            }
            index.emplace(key, items.size());
            items.emplace_back(key, std::move(value));
        }
        const V* get(std::string_view key) const
        {
            auto it = index.find(key);
            return it == index.end() ? nullptr : &items[it->second].second;
        }
        [[nodiscard]] bool has(std::string_view key) const
        {
            return index.find(key) != index.end();
        }
    };

    /// A participant band of a choreography activity's shape: which participant, and where
    /// (`top_initiating`, `bottom_non_initiating`, `middle_…`), top to bottom.
    struct Band {
        std::string participant;
        std::string kind;
        double y = 0;
    };

    struct Plane {
        std::string name;
        LinkedMap<DiShape> shapes;
        LinkedMap<std::vector<Point>> edges;
    };

    using Nodes = std::vector<const XmlNode*>;

    /// Child elements, ignoring namespace prefixes.
    Nodes kids(const XmlNode& n, std::string_view name)
    {
        Nodes out;
        for (const auto& c : n.children) {
            if (local(c->name) == name) {
                out.push_back(c.get());
            }
        }
        return out;
    }
    const XmlNode* kid(const XmlNode& n, std::string_view name)
    {
        for (const auto& c : n.children) {
            if (local(c->name) == name) {
                return c.get();
            }
        }
        return nullptr;
    }
    std::string text_of(const XmlNode* n)
    {
        if (!n) {
            return "";
        }
        std::string out = n->text;
        for (const auto& c : n->children) {
            out += text_of(c.get());
        }
        return out;
    }
    std::string trimmed(std::string_view s) { return std::string(js_trim(s)); }

    /// `n.attrs[key]`, as an optional.
    std::optional<std::string> attr(const XmlNode& n, std::string_view key)
    {
        const std::string* v = n.attr(key);
        return v ? std::optional<std::string>(*v) : std::nullopt;
    }
    /// `n.attrs[key] ?? ''`.
    std::string attr_or(const XmlNode& n, std::string_view key)
    {
        const std::string* v = n.attr(key);
        return v ? *v : std::string();
    }
    /// `n.attrs[key] === value`.
    bool attr_is(const XmlNode& n, std::string_view key, std::string_view value)
    {
        const std::string* v = n.attr(key);
        return v && *v == value;
    }
    /// `Number(v) || 0`.
    double number_or_zero(const std::string* v)
    {
        if (!v) {
            return 0;
        }
        double d = js_to_number(*v);
        return std::isnan(d) || d == 0 ? 0 : d;
    }

    bool is_non_visual(std::string_view t)
    {
        static const std::set<std::string, std::less<>> kNonVisual { "extensionElements",
            "documentation", "incoming", "outgoing", "ioSpecification", "property", "dataObject",
            "laneSet", "auditing", "monitoring", "supportedInterfaceRef", "resourceRole",
            "performer", "humanPerformer", "potentialOwner", "standardLoopCharacteristics",
            "multiInstanceLoopCharacteristics", "correlationSubscription", "eventDefinitionRef",
            "dataInputAssociation", "dataOutputAssociation", "inputSet", "outputSet", "script",
            "rendering", "ioBinding", "completionCondition", "participantRef", "messageFlowRef",
            "correlationKey", "category", "categoryValue", "participant", "categoryValueRef",
            "participantAssociation", "messageFlowAssociation", "conversationAssociation" };
        return kNonVisual.count(t) > 0;
    }

} // namespace

ImportResult import_bpmn(std::string_view xml, const BpmnOptions& options)
{
    ModelBuilder b;
    const bool keep = options.keep_geometry;
    ImportStats stats { { { "elements", 0 }, { "relationships", 0 }, { "views", 0 },
        { "planes", 0 } } };

    auto doc = parse_xml(xml);
    const XmlNode* definitions = nullptr;
    for (const auto& c : doc->children) {
        if (local(c->name) == "definitions") {
            definitions = c.get();
            break;
        }
    }
    if (!definitions) {
        b.drop("Not a BPMN 2.0 file: no <definitions>", std::nullopt, "definitions");
        ImportResult r = b.result();
        r.report.stats = std::move(stats.counts);
        return r;
    }
    b.use_library("bpmn", "^1", "bpmn");

    // Every element by id (the last one wins).
    std::map<std::string, const XmlNode*, std::less<>> by_id;
    // And the element each property is a child of.
    std::map<const XmlNode*, const XmlNode*> parent_node;
    auto index = [&](auto& self, const XmlNode& n) -> void {
        if (const std::string* id = n.attr("id"); id && !id->empty()) {
            by_id[*id] = &n;
        }
        for (const auto& c : n.children) {
            if (local(c->name) == "property") {
                parent_node[c.get()] = &n;
            }
            self(self, *c);
        }
    };
    index(index, *definitions);
    auto lookup = [&](std::string_view id) -> const XmlNode* {
        auto it = by_id.find(id);
        return it == by_id.end() ? nullptr : it->second;
    };
    std::map<std::string, std::string, std::less<>> namespaces;
    for (const auto& [k, v] : definitions->attrs) {
        if (k.rfind("xmlns:", 0) == 0) {
            namespaces[k.substr(6)] = v;
        }
    }

    // ---------------------------------------------------------------- diagram interchange
    std::vector<Plane> planes;
    LinkedMap<DiShape> di_shapes;
    // Participant bands, by the choreography activity whose shape they are drawn on. A band's shape
    // names the participant, not the activity: it is a part of the activity's drawing, not a pool.
    std::map<std::string, std::vector<Band>, std::less<>> bands_of;
    for (const XmlNode* diagram : kids(*definitions, "BPMNDiagram")) {
        for (const XmlNode* plane : kids(*diagram, "BPMNPlane")) {
            Plane p;
            std::string dn = attr_or(*diagram, "name"), pe = attr_or(*plane, "bpmnElement"),
                        di = attr_or(*diagram, "id");
            p.name = !dn.empty() ? dn : !pe.empty() ? pe : !di.empty() ? di : "diagram";
            // The element each shape of the plane draws, by the shape's id, for the bands that name
            // it.
            std::map<std::string, std::string, std::less<>> drawn_by;
            for (const XmlNode* s : kids(*plane, "BPMNShape")) {
                if (std::string sid = attr_or(*s, "id"); !sid.empty()) {
                    drawn_by[sid] = attr_or(*s, "bpmnElement");
                }
            }
            for (const XmlNode* s : kids(*plane, "BPMNShape")) {
                const XmlNode* bounds = kid(*s, "Bounds");
                std::string ref = attr_or(*s, "bpmnElement");
                if (!bounds || ref.empty()) {
                    continue;
                }
                if (const std::string* on = s->attr("choreographyActivityShape")) {
                    // A participant's first band is the one that orders the facts: another diagram
                    // drawing the activity draws the same participants.
                    if (auto activity = drawn_by.find(*on);
                        activity != drawn_by.end() && !activity->second.empty()) {
                        auto& bands = bands_of[activity->second];
                        if (std::ranges::find(bands, ref, &Band::participant) == bands.end()) {
                            bands.push_back({ ref, attr_or(*s, "participantBandKind"),
                                number_or_zero(bounds->attr("y")) });
                        }
                    }
                    continue;
                }
                DiShape shape;
                shape.bounds = { number_or_zero(bounds->attr("x")),
                    number_or_zero(bounds->attr("y")), number_or_zero(bounds->attr("width")),
                    number_or_zero(bounds->attr("height")) };
                if (auto v = attr(*s, "isExpanded")) {
                    shape.expanded = *v == "true";
                }
                if (auto v = attr(*s, "isHorizontal")) {
                    shape.horizontal = *v != "false";
                }
                if (auto v = attr(*s, "isMarkerVisible")) {
                    shape.marker_visible = *v == "true";
                }
                p.shapes.set(ref, shape);
                if (!di_shapes.has(ref)) {
                    di_shapes.set(ref, shape);
                }
            }
            for (const XmlNode* e : kids(*plane, "BPMNEdge")) {
                std::string ref = attr_or(*e, "bpmnElement");
                if (ref.empty()) {
                    continue;
                }
                std::vector<Point> points;
                for (const XmlNode* w : kids(*e, "waypoint")) {
                    points.push_back(
                        { number_or_zero(w->attr("x")), number_or_zero(w->attr("y")) });
                }
                p.edges.set(ref, std::move(points));
            }
            planes.push_back(std::move(p));
        }
    }
    stats["planes"] = static_cast<double>(planes.size());
    auto di_of = [&](const XmlNode& n) { return di_shapes.get(attr_or(n, "id")); };

    // ---------------------------------------------------------------- elements
    auto key_of = [&](std::string_view id) { return b.has(id); };

    /// `kind` is nothing for a line, whose kind and ends say its type.
    auto properties = [&](const XmlNode& n, std::string_view type,
                          std::optional<std::string_view> kind) {
        Properties props;
        // The kind says the type, unless it stands for several (`implicitThrowEvent` is a
        // bpmn:throw, `dataStore` a bpmn:datastore): then which one it was, for the exporter.
        if (kind && library::bpmn_type_for_kind(*kind) != type) {
            props.set("bpmn.element", std::string(type));
        }
        if (const std::string* id = n.attr("id"); id && !id->empty()) {
            props.set("bpmn.id", *id);
        }
        for (const auto& [k, v] : n.attrs) {
            // A boundary event's attachedToRef is its `on`, set where the event is added.
            if (k == "id" || k == "name" || k == "attachedToRef" || k.rfind("xmlns", 0) == 0) {
                continue;
            }
            if (library::bpmn_fact_attribute(type, k)) {
                continue;
            }
            // What the export writes from the item alone: a line's ends, a group's
            // categoryValueRef.
            const auto writes = library::bpmn_export_writes(type, !kind, k);
            if (writes == library::BpmnExportWrites::Itself) {
                continue;
            }
            // A standard attribute is `bpmn.<name>` exactly where the export reads that key
            // or writes it back. Anything else is kept as written, like a vendor's: a retired
            // key (an adHocSubProcess's triggeredByEvent, which no fact holds), an event's
            // own messageRef.
            if (writes == library::BpmnExportWrites::FromProperty
                || library::bpmn_written_back(type, !kind, k)) {
                props.set("bpmn." + k, v);
            } else {
                props.set("bpmn.attr." + k, v);
            }
        }
        const XmlNode* ext = kid(n, "extensionElements");
        if (ext && !ext->children.empty()) {
            std::string joined;
            for (const auto& c : ext->children) {
                joined += serialize_xml(*c);
            }
            props.set("bpmn.extensions", joined);
        }
        // Namespaces of vendor attributes and extensions, so the exporter can declare them
        // again.
        std::vector<std::string> prefixes;
        auto add_prefix = [&](std::string p) {
            for (const auto& q : prefixes) {
                if (q == p) {
                    return;
                }
            }
            prefixes.push_back(std::move(p));
        };
        for (const auto& [k, _] : props) {
            if (k.rfind("bpmn.attr.", 0) == 0 && k.find(':') != std::string::npos) {
                add_prefix(k.substr(10, k.find(':') - 10));
            }
        }
        if (const std::string* ext_text = props.find("bpmn.extensions")) {
            static const js::Regex kPrefix("<\\/?([\\w.-]+):");
            // Every match starts at '<': try only there instead of running the matcher at
            // every byte.
            const std::string_view text = *ext_text;
            for (std::size_t at = text.find('<'); at != std::string_view::npos;
                at = text.find('<', at)) {
                if (auto m = kPrefix.match_at(text, at)) {
                    add_prefix(m->str(1));
                    at = m->end(); // where match_all would resume: a match is never empty
                } else {
                    ++at;
                }
            }
        }
        for (const auto& prefix : prefixes) {
            auto it = namespaces.find(prefix);
            if (it != namespaces.end() && !it->second.empty()) {
                props.set("bpmn.xmlns." + prefix, it->second);
            }
        }
        return props;
    };
    auto documentation = [&](const XmlNode& n) {
        std::string out;
        bool first = true;
        for (const XmlNode* d : kids(n, "documentation")) {
            if (!first) {
                out += "\n";
            }
            first = false;
            out += text_of(d);
        }
        return trimmed(out);
    };

    /// An event's definitions: its own, then those it refers to.
    auto definitions_of = [&](const XmlNode& n) {
        Nodes defs;
        for (const auto& c : n.children) {
            if (library::bpmn_trigger(local(c->name))) {
                defs.push_back(c.get());
            }
        }
        for (const XmlNode* r : kids(n, "eventDefinitionRef")) {
            const XmlNode* target = lookup(trimmed(text_of(r)));
            if (target && library::bpmn_trigger(local(target->name))) {
                defs.push_back(target);
            }
        }
        return defs;
    };

    auto word = [](std::string name, std::string value) {
        return Fact { std::move(name), { std::move(value) }, FactValueKind::Word };
    };
    /// The ids of the drawn elements among XML ids (`{ref}` for one), as an element fact; nothing
    /// when none is drawn.
    auto element_fact
        = [&](std::string name, const std::vector<std::string>& refs) -> std::optional<Fact> {
        Fact fact { std::move(name), { }, FactValueKind::Element };
        for (const auto& ref : refs) {
            if (auto id = b.id(ref)) {
                fact.values.push_back(*id);
            }
        }
        if (fact.values.empty()) {
            return std::nullopt;
        }
        return fact;
    };

    /// The facts BPMN states about a node, in the order the bpmn library declares them. Only what
    /// differs from a fact's default is written.
    auto facts_of = [&](const XmlNode& n, std::string_view type, std::string_view kind,
                        const Nodes& defs) {
        Facts facts;
        if (is_event(type)) {
            if (defs.size() == 1) {
                facts.push_back(
                    word("trigger", std::string(*library::bpmn_trigger(local(defs[0]->name)))));
            } else if (defs.size() > 1) {
                facts.push_back(word("trigger",
                    attr_is(n, "parallelMultiple", "true") ? "parallelmultiple" : "multiple"));
            }
            if ((type == "startEvent" && attr_is(n, "isInterrupting", "false"))
                || (type == "boundaryEvent" && attr_is(n, "cancelActivity", "false"))) {
                facts.push_back(word("interrupting", "false"));
            }
        }
        if (is_task(type) || is_subprocess(type)) {
            const XmlNode* loop = kid(n, "standardLoopCharacteristics");
            if (!loop) {
                loop = kid(n, "multiInstanceLoopCharacteristics");
            }
            if (loop) {
                if (auto value
                    = loop_value(local(loop->name), attr_is(*loop, "isSequential", "true"))) {
                    facts.push_back(word("loop", std::string(*value)));
                }
            }
            if (attr_is(n, "isForCompensation", "true")) {
                facts.push_back(word("compensation", "true"));
            }
        }
        if (type == "callActivity") {
            // A call activity that calls a global task draws that task's icon.
            if (const XmlNode* called = lookup(attr_or(n, "calledElement"))) {
                if (auto value = library::bpmn_calls_for_global(local(called->name))) {
                    facts.push_back(word("calls", std::string(*value)));
                }
            }
        }
        if (type == "receiveTask" && attr_is(n, "instantiate", "true")) {
            facts.push_back(word("instantiate", "true"));
        }
        if (type == "eventBasedGateway") {
            if (attr_is(n, "instantiate", "true")) {
                facts.push_back(word("instantiate", "true"));
            }
            if (attr_is(n, "eventGatewayType", "Parallel")) {
                facts.push_back(word("parallel", "true"));
            }
        }
        if (kind == "dataobject" || kind == "datainput" || kind == "dataoutput") {
            const XmlNode* target
                = type == "dataObjectReference" ? lookup(attr_or(n, "dataObjectRef")) : &n;
            if (target && attr_is(*target, "isCollection", "true")) {
                facts.push_back(word("collection", "true"));
            }
            if (const XmlNode* state = kid(n, "dataState");
                state && !attr_or(*state, "name").empty()) {
                facts.push_back(
                    Fact { "state", { trimmed(attr_or(*state, "name")) }, FactValueKind::Text });
            }
        }
        if (type == "participant" && kid(n, "participantMultiplicity")) {
            facts.push_back(word("multiple", "true"));
        }
        if (is_choreography(type)) {
            // Participants are pools; one the diagram does not draw cannot be named, so it is
            // reported.
            std::vector<std::string> refs;
            for (const XmlNode* r : kids(n, "participantRef")) {
                refs.push_back(trimmed(text_of(r)));
            }
            // Its bands say which participant is drawn where: the library draws the first party at
            // the top and the second at the bottom, so the top band's comes first, the bottom
            // band's second and the middle bands' after them, top to bottom. Participants without a
            // band follow.
            std::string band_initiator;
            if (auto found = bands_of.find(attr_or(n, "id")); found != bands_of.end()) {
                auto rank = [](const Band& band) {
                    return band.kind.starts_with("top")   ? 0
                        : band.kind.starts_with("bottom") ? 1
                                                          : 2;
                };
                std::vector<Band> bands = found->second;
                std::ranges::stable_sort(bands, [&](const Band& a, const Band& c) {
                    return rank(a) != rank(c) ? rank(a) < rank(c) : a.y < c.y;
                });
                std::vector<std::string> ordered;
                for (const Band& band : bands) {
                    if (std::ranges::find(refs, band.participant) == refs.end()) {
                        b.drop("<" + std::string(type) + " id=\"" + attr_or(n, "id")
                                + "\"> has a band for " + band.participant
                                + ", which is not one of its participants",
                            std::nullopt, "participantBandKind");
                        continue;
                    }
                    ordered.push_back(band.participant);
                    if (band_initiator.empty() && band.kind.ends_with("_initiating")
                        && !band.kind.ends_with("non_initiating")) {
                        band_initiator = band.participant;
                    }
                }
                for (const auto& ref : refs) {
                    if (std::ranges::find(ordered, ref) == ordered.end()) {
                        ordered.push_back(ref);
                    }
                }
                refs = std::move(ordered);
            }
            if (auto fact = element_fact("party", refs)) {
                facts.push_back(std::move(*fact));
            }
            for (const auto& ref : refs) {
                if (!b.has(ref)) {
                    b.drop("<" + std::string(type) + " id=\"" + attr_or(n, "id")
                            + "\"> names participant " + ref + ", which is not drawn",
                        std::nullopt, "participantRef");
                }
            }
            // The initiating band says it when the activity does not.
            std::string initiator = attr_or(n, "initiatingParticipantRef");
            if (initiator.empty()) {
                initiator = band_initiator;
            }
            if (auto fact = element_fact("initiator", { initiator })) {
                facts.push_back(std::move(*fact));
            } else if (!initiator.empty()) {
                b.drop("<" + std::string(type) + " id=\"" + attr_or(n, "id")
                        + "\"> is initiated by " + initiator + ", which is not drawn",
                    std::nullopt, "initiatingParticipantRef");
            }
            if (auto loop = library::bpmn_loop_for_loop_type(attr_or(n, "loopType"))) {
                facts.push_back(word("loop", std::string(*loop)));
            }
        }
        return facts;
    };

    auto name_of = [&](const XmlNode& n, std::string_view type) -> std::string {
        if (type == "textAnnotation") {
            return trimmed(text_of(kid(n, "text")));
        }
        if (type == "group") {
            const XmlNode* value = lookup(attr_or(n, "categoryValueRef"));
            if (value && value->attr("value")) {
                return trimmed(*value->attr("value"));
            }
            return trimmed(attr_or(n, "name"));
        }
        if (type == "participant" && attr_or(n, "name").empty()) {
            const XmlNode* process = lookup(attr_or(n, "processRef"));
            return trimmed(process ? attr_or(*process, "name") : std::string());
        }
        return trimmed(collapse_whitespace(attr_or(n, "name")));
    };

    // What an event's definitions name (a timer's expression, a message) is kept as properties of
    // its node until the language has facts for it, and so is a script.
    auto describe = [&](const XmlNode& n, const Nodes& defs, Properties& props) {
        if (defs.size() > 1) {
            // `trigger multiple` says there are several; which ones, for the exporter.
            std::string list;
            for (const XmlNode* d : defs) {
                list += (list.empty() ? "" : ",")
                    + std::string(*library::bpmn_trigger(local(d->name)));
            }
            props.set("bpmn.triggers", list);
        }
        // The ids of its own definitions, in order, so the exporter writes them back.
        std::string ids;
        bool any_id = false, first = true;
        for (const auto& c : n.children) {
            if (!library::bpmn_trigger(local(c->name))) {
                continue;
            }
            std::string did = attr_or(*c, "id");
            any_id = any_id || !did.empty();
            if (!first) {
                ids += ",";
            }
            first = false;
            ids += did;
        }
        if (any_id) {
            props.set("bpmn.definitionIds", ids);
        }
        for (const XmlNode* d : defs) {
            std::string timer;
            for (std::size_t i = 0; i < d->children.size(); ++i) {
                if (i) {
                    timer += ";";
                }
                timer += std::string(local(d->children[i]->name)) + "="
                    + trimmed(text_of(d->children[i].get()));
            }
            if (!timer.empty() && local(d->name) == "timerEventDefinition") {
                props.set("bpmn.timer", timer);
            }
            for (const char* ref :
                { "messageRef", "signalRef", "errorRef", "escalationRef", "activityRef" }) {
                std::string v = attr_or(*d, ref);
                if (!v.empty()) {
                    props.set(std::string("bpmn.") + ref, v);
                }
            }
            if (const XmlNode* condition = kid(*d, "condition")) {
                props.set("bpmn.condition", trimmed(text_of(condition)));
            }
            if (local(d->name) == "linkEventDefinition") {
                std::string name = attr_or(*d, "name");
                if (!name.empty()) {
                    props.set("bpmn.link", name);
                }
            }
        }
        if (const XmlNode* script = kid(n, "script")) {
            props.set("bpmn.script", text_of(script));
        }
        // A multi-instance pool's bounds, when they are not the 2..2 the export writes by default
        // (`..` when it states none).
        if (const XmlNode* m = kid(n, "participantMultiplicity")) {
            std::string min = attr_or(*m, "minimum"), max = attr_or(*m, "maximum");
            if (!(min == "2" && max == "2")) {
                props.set("bpmn.multiplicity", min + ".." + max);
            }
        }
    };
    auto add_node = [&](const XmlNode& n, const std::string& type,
                        const std::optional<std::string>& parent) -> std::optional<std::string> {
        std::string id = attr_or(n, "id");
        if (id.empty()) {
            b.drop("<" + type + "> without an id", std::nullopt, "element " + type);
            return std::nullopt;
        }
        auto kind = kind_for_type(type, attr_is(n, "triggeredByEvent", "true"));
        if (!kind) {
            b.drop("<" + type + "> is not imported", std::nullopt, "element " + type);
            return std::nullopt;
        }
        std::optional<Style> style;
        const DiShape* di = di_shapes.get(id);
        if (type == "participant" || type == "lane") {
            Style s;
            // bpmn:pool and bpmn:lane turn their name by default, so a horizontal pool says so.
            s.set("horizontal", di && di->horizontal == false ? "1" : "0");
            style = std::move(s);
        } else if (type == "exclusiveGateway" && di && di->marker_visible == false) {
            // DI says the X is not drawn; without DI there is no reason to hide it.
            style = Style { { "gatewayMarker", "0" } };
        }
        std::string description = documentation(n);
        ElementInit init;
        init.kind = "bpmn:" + std::string(*kind);
        init.name = name_of(n, type);
        init.parent = parent;
        init.style = std::move(style);
        if (!description.empty()) {
            init.description = description;
        }
        const Nodes defs = is_event(type) ? definitions_of(n) : Nodes { };
        init.properties = properties(n, type, *kind);
        describe(n, defs, *init.properties);
        init.facts = facts_of(n, type, *kind, defs);
        b.add_element(id, std::move(init));
        ++stats["elements"];
        ++stats["type:" + type];
        return id;
    };

    /// Lanes of a process: flow node id → lane id (the innermost lane listing it). A lane lists its
    /// flow nodes without owning them: they stay in the pool and are `in` the lane. A child lane
    /// set is owned by its lane.
    std::map<std::string, std::string, std::less<>> lane_of;
    auto lane_for = [&](std::string_view id) -> std::optional<std::string> {
        auto it = lane_of.find(id);
        return it == lane_of.end() ? std::nullopt : std::optional<std::string>(it->second);
    };
    auto add_lanes = [&](auto& self, const XmlNode& lane_set,
                         const std::optional<std::string>& parent) -> void {
        for (const XmlNode* lane : kids(lane_set, "lane")) {
            auto key = add_node(*lane, "lane", parent);
            if (!key) {
                continue;
            }
            for (const XmlNode* ref : kids(*lane, "flowNodeRef")) {
                lane_of[trimmed(text_of(ref))] = *key;
            }
            if (const XmlNode* child = kid(*lane, "childLaneSet")) {
                self(self, *child, *key);
            }
        }
    };

    /// Puts the element added as `key` in the lane that lists it, if one does.
    auto join_lane = [&](const std::string& key) {
        auto lane = lane_for(key);
        if (!lane) {
            return;
        }
        auto lane_id = b.id(*lane);
        if (lane_id) {
            b.patch(key, [&](Element& e) { e.member_of.push_back(*lane_id); });
        }
    };

    /// The flow elements of a process or sub-process, under `parent`.
    auto add_contents = [&](auto& self, const XmlNode& container,
                            const std::optional<std::string>& parent, bool in_lanes) -> void {
        Nodes later;
        std::vector<std::pair<const XmlNode*, std::string>> nested;
        // Process data inputs and outputs are drawn when the diagram shows them.
        if (const XmlNode* io = kid(container, "ioSpecification")) {
            Nodes ds = kids(*io, "dataInput");
            for (const XmlNode* d : kids(*io, "dataOutput")) {
                ds.push_back(d);
            }
            for (const XmlNode* d : ds) {
                if (di_of(*d)) {
                    add_node(*d, std::string(local(d->name)), parent);
                }
            }
        }
        for (const auto& child : container.children) {
            const XmlNode& n = *child;
            std::string type(local(n.name));
            if (is_non_visual(type) || is_flow(type) || type.ends_with("EventDefinition")) {
                continue;
            }
            if (type == "boundaryEvent") {
                later.push_back(&n);
                continue;
            }
            // Definitions that are only drawn when the diagram shows them.
            if ((type == "dataStore" || type == "message") && !di_of(n)) {
                continue;
            }
            bool visual = is_event(type) || is_task(type) || is_subprocess(type) || is_gateway(type)
                || is_data(type) || is_artifact(type) || is_choreography(type)
                || is_conversation(type);
            if (!visual) {
                b.drop("<" + type + "> is not imported", std::nullopt, "element " + type);
                continue;
            }
            auto key = add_node(n, type, parent);
            if (!key) {
                continue;
            }
            if (in_lanes) {
                join_lane(*key);
            }
            if (is_subprocess(type) || type == "subChoreography") {
                nested.emplace_back(&n, *key);
            }
        }
        for (const XmlNode* n : later) {
            auto host = attr(*n, "attachedToRef");
            bool host_known = host && !host->empty() && key_of(*host);
            // Boundary events sit next to their activity: same parent, `on` the activity.
            std::optional<ElementId> host_parent;
            if (host_known) {
                host_parent = b.model().elements.find(*b.id(*host))->parent;
            }
            std::optional<std::string> parent_key;
            if (host_parent) {
                parent_key = b.key_of(*host_parent);
            } else {
                parent_key = parent;
            }
            if (!host_known) {
                auto id = attr(*n, "id");
                b.drop("Boundary event " + (id ? *id : std::string("undefined"))
                        + " is attached to an unknown activity",
                    std::nullopt, "boundaryEvent");
            }
            if (auto key = add_node(*n, "boundaryEvent", parent_key)) {
                // Only in a lane that lists it: a boundary event the file leaves out stays in no
                // lane, so the export lists what the file listed.
                if (in_lanes) {
                    join_lane(*key);
                }
                if (host_known) {
                    ElementId on = *b.id(*host);
                    b.patch(*key, [&](Element& e) { e.on = std::move(on); });
                }
            }
        }
        for (const auto& [n, id] : nested) {
            self(self, *n, id, false);
        }
    };

    Nodes processes = kids(*definitions, "process");
    std::set<std::string, std::less<>> used;
    // The pool each process drawn as one is in.
    std::map<const XmlNode*, std::string> pool_of_process;
    Nodes collaborations = kids(*definitions, "collaboration");
    for (const XmlNode* c : kids(*definitions, "choreography")) {
        collaborations.push_back(c);
    }
    for (const XmlNode* c : kids(*definitions, "globalConversation")) {
        collaborations.push_back(c);
    }
    for (const XmlNode* collaboration : collaborations) {
        for (const XmlNode* participant : kids(*collaboration, "participant")) {
            auto key = add_node(*participant, "participant", std::nullopt);
            if (!key) {
                continue;
            }
            const XmlNode* process = lookup(attr_or(*participant, "processRef"));
            if (process && local(process->name) == "process"
                && !used.count(attr_or(*process, "id"))) {
                used.insert(attr_or(*process, "id"));
                pool_of_process[process] = *key;
                std::string pname = attr_or(*process, "name");
                if (!pname.empty()) {
                    b.set_property(*key, "bpmn.processName", pname);
                }
                std::string exec = attr_or(*process, "isExecutable");
                if (!exec.empty()) {
                    b.set_property(*key, "bpmn.isExecutable", exec);
                }
                for (const XmlNode* set : kids(*process, "laneSet")) {
                    add_lanes(add_lanes, *set, *key);
                }
                add_contents(add_contents, *process, *key, true);
            }
        }
        // Conversations, choreography activities and artifacts of the collaboration itself.
        add_contents(add_contents, *collaboration, std::nullopt, false);
    }
    for (const XmlNode* process : processes) {
        if (used.count(attr_or(*process, "id"))) {
            continue;
        }
        for (const XmlNode* set : kids(*process, "laneSet")) {
            add_lanes(add_lanes, *set, std::nullopt);
        }
        add_contents(add_contents, *process, std::nullopt, true);
    }
    // Root-level elements that are only drawn when the diagram shows them (messages, data stores).
    for (const auto& child : definitions->children) {
        std::string type(local(child->name));
        if ((type == "message" || type == "dataStore") && di_of(*child)
            && !b.has(attr_or(*child, "id"))) {
            add_node(*child, type, std::nullopt);
        }
    }

    // A process's (or a sub-process's) properties are its data, which BPMN does not draw. One that
    // a data association reads or writes is a data object of the process (`bpmn.element
    // "property"`), so the association is a line to it; views from diagram interchange leave it
    // out, as the diagram does.
    auto walk_properties = [&](auto& self, const XmlNode& n) -> void {
        for (const auto& child : n.children) {
            const XmlNode& c = *child;
            std::string type(local(c.name));
            if (type == "dataInputAssociation" || type == "dataOutputAssociation") {
                Nodes ends = kids(c, "sourceRef");
                if (const XmlNode* target = kid(c, "targetRef")) {
                    ends.push_back(target);
                }
                for (const XmlNode* end : ends) {
                    std::string ref = trimmed(text_of(end));
                    const XmlNode* property = lookup(ref);
                    if (!property || local(property->name) != "property" || b.has(ref)) {
                        continue;
                    }
                    auto owner = parent_node.find(property);
                    if (owner == parent_node.end()) {
                        continue;
                    }
                    const XmlNode& container = *owner->second;
                    const std::string container_type(local(container.name));
                    // An activity's or an event's own properties are its insides, which the import
                    // does not draw: a data association to one is reported, as before.
                    std::optional<std::string> parent;
                    if (container_type == "process") {
                        if (auto pool = pool_of_process.find(&container);
                            pool != pool_of_process.end()) {
                            parent = pool->second;
                        }
                    } else if (is_subprocess(container_type) && b.has(attr_or(container, "id"))) {
                        parent = attr_or(container, "id");
                    } else {
                        continue;
                    }
                    add_node(*property, "property", parent);
                }
            }
            self(self, c);
        }
    };
    walk_properties(walk_properties, *definitions);

    // ---------------------------------------------------------------- flows
    // The flows an association is drawn to: they are named, so the association can name them.
    std::set<std::string, std::less<>> associated_flows;
    auto find_associated = [&](auto& self, const XmlNode& n) -> void {
        for (const auto& child : n.children) {
            if (local(child->name) == "association") {
                for (const char* end : { "sourceRef", "targetRef" }) {
                    if (const XmlNode* other = lookup(attr_or(*child, end));
                        other && is_flow(local(other->name))) {
                        associated_flows.insert(attr_or(*child, end));
                    }
                }
            }
            self(self, *child);
        }
    };
    find_associated(find_associated, *definitions);
    std::map<std::string, RelationshipId, std::less<>> flow_ids;
    /// An end of a flow: a drawn element, or for an association (`on_lines`) a flow added already
    /// and named for it.
    auto end_of
        = [&](const std::optional<std::string>& ref, bool on_lines) -> std::optional<Endpoint> {
        if (!ref || ref->empty()) {
            return std::nullopt;
        }
        if (key_of(*ref)) {
            return Endpoint { *b.id(*ref) };
        }
        if (!on_lines || !associated_flows.count(*ref)) {
            return std::nullopt;
        }
        if (auto flow = flow_ids.find(*ref); flow != flow_ids.end()) {
            return Endpoint { ElementId { }, flow->second };
        }
        return std::nullopt;
    };
    auto add_flow = [&](const XmlNode& n, const std::string& type,
                        const std::optional<std::string>& source,
                        const std::optional<std::string>& target) {
        auto s = end_of(source, type == "association");
        auto t = end_of(target, type == "association");
        if (!s || !t) {
            b.drop(type + " " + attr_or(n, "id") + " connects " + (source ? *source : "?") + " → "
                    + (target ? *target : "?") + ", which are not both drawn elements",
                std::nullopt, "flow " + type);
            return;
        }
        // The line's kind and its ends say the flow's type; a plain `->` is a sequence flow.
        Properties props = properties(n, type, std::nullopt);
        std::optional<std::string> kind;
        Facts facts;
        if (type == "sequenceFlow") {
            const XmlNode* src = lookup(*source);
            if (const XmlNode* condition = kid(n, "conditionExpression")) {
                facts.push_back(
                    Fact { "condition", { trimmed(text_of(condition)) }, FactValueKind::Text });
            }
            if (src && attr(*src, "default") == attr(n, "id")) {
                facts.push_back(word("default", "true"));
            }
        } else if (type == "messageFlow") {
            kind = "bpmn:messageflow";
            // The message it carries, when the diagram draws it.
            if (auto fact = element_fact("message", { attr_or(n, "messageRef") })) {
                facts.push_back(std::move(*fact));
                props.erase("bpmn.messageRef");
            }
        } else if (type == "conversationLink") {
            kind = "bpmn:conversationlink";
        } else if (type == "association") {
            kind = "bpmn:association";
            auto direction = attr(n, "associationDirection");
            if (direction == "One") {
                facts.push_back(word("towards", "target"));
            } else if (direction == "Both") {
                facts.push_back(word("towards", "both"));
            }
        } else {
            kind = "bpmn:dataassociation";
        }
        std::string label = trimmed(collapse_whitespace(attr_or(n, "name")));
        RelationshipInit init;
        if (!label.empty()) {
            init.label = label;
        }
        init.kind = std::move(kind);
        init.properties = std::move(props);
        init.facts = std::move(facts);
        std::string id = attr_or(n, "id");
        init.named = !id.empty() && associated_flows.count(id) > 0;
        auto rel = b.add_relationship(*s, *t, std::move(init));
        if (!rel) {
            return;
        }
        if (!id.empty()) {
            flow_ids[id] = *rel;
        }
        ++stats["relationships"];
        ++stats["type:" + type];
    };
    // Associations drawn to a flow, added once the flows are.
    Nodes to_flows;
    auto walk_flows = [&](auto& self, const XmlNode& n) -> void {
        for (const auto& child : n.children) {
            const XmlNode& c = *child;
            std::string type(local(c.name));
            if (type == "association"
                && (associated_flows.count(attr_or(c, "sourceRef"))
                    || associated_flows.count(attr_or(c, "targetRef")))) {
                to_flows.push_back(&c);
            } else if (type == "sequenceFlow" || type == "messageFlow" || type == "association"
                || type == "conversationLink") {
                add_flow(c, type, attr(c, "sourceRef"), attr(c, "targetRef"));
            } else if (type == "dataInputAssociation" || type == "dataOutputAssociation") {
                // Inside an activity: data → activity, or activity → data.
                auto activity = attr(n, "id");
                std::vector<std::string> sources;
                for (const XmlNode* r : kids(c, "sourceRef")) {
                    sources.push_back(trimmed(text_of(r)));
                }
                std::string target = trimmed(text_of(kid(c, "targetRef")));
                if (type == "dataInputAssociation") {
                    // The target is usually the activity's own (undrawn) data input: draw it to the
                    // activity.
                    for (const auto& s : sources) {
                        add_flow(c, type, s, key_of(target) ? std::optional(target) : activity);
                    }
                } else {
                    std::string first = sources.empty() ? std::string() : sources[0];
                    add_flow(c, type,
                        key_of(first) ? std::optional<std::string>(sources[0]) : activity, target);
                }
            }
            if (!is_flow(type)) {
                self(self, c);
            }
        }
    };
    walk_flows(walk_flows, *definitions);
    // A line ending on a line is drawn to its middle (one drawn to an association that is itself
    // drawn to a flow comes after it, and is dropped when that one comes later in the file).
    for (const XmlNode* n : to_flows) {
        add_flow(*n, "association", attr(*n, "sourceRef"), attr(*n, "targetRef"));
    }

    // Groups: a group shows a category value, and the flow elements that name that value in their
    // categoryValueRef are `in` the group, without it owning them.
    std::map<std::string, std::vector<std::string>, std::less<>> groups_of_value;
    auto find_groups = [&](auto& self, const XmlNode& n) -> void {
        for (const auto& child : n.children) {
            if (local(child->name) == "group" && b.has(attr_or(*child, "id"))) {
                std::string value = attr_or(*child, "categoryValueRef");
                if (!value.empty()) {
                    groups_of_value[value].push_back(attr_or(*child, "id"));
                }
            }
            self(self, *child);
        }
    };
    find_groups(find_groups, *definitions);
    auto join_groups = [&](auto& self, const XmlNode& n) -> void {
        for (const auto& child : n.children) {
            const XmlNode& c = *child;
            std::vector<ElementId> groups;
            for (const XmlNode* ref : kids(c, "categoryValueRef")) {
                auto it = groups_of_value.find(trimmed(text_of(ref)));
                if (it == groups_of_value.end()) {
                    continue;
                }
                for (const auto& g : it->second) {
                    if (auto gid = b.id(g);
                        gid && std::find(groups.begin(), groups.end(), *gid) == groups.end()) {
                        groups.push_back(*gid);
                    }
                }
            }
            if (!groups.empty()) {
                std::string id = attr_or(c, "id");
                auto join = [&](std::vector<ElementId>& member_of) {
                    for (const auto& g : groups) {
                        if (std::find(member_of.begin(), member_of.end(), g) == member_of.end()) {
                            member_of.push_back(g);
                        }
                    }
                };
                if (auto flow = flow_ids.find(id); flow != flow_ids.end()) {
                    b.patch_relationship(flow->second, [&](Relationship& r) { join(r.member_of); });
                } else if (auto own = b.id(id);
                    own && std::find(groups.begin(), groups.end(), *own) == groups.end()) {
                    b.patch(id, [&](Element& e) { join(e.member_of); });
                }
            }
            self(self, c);
        }
    };
    if (!groups_of_value.empty()) {
        join_groups(join_groups, *definitions);
    }

    // ---------------------------------------------------------------- views
    auto relative = [](const Box& box, const Point& p) -> Point {
        return {
            box.width != 0 ? std::min(1.0, std::max(0.0, round2((p.x - box.x) / box.width))) : 0.5,
            box.height != 0 ? std::min(1.0, std::max(0.0, round2((p.y - box.y) / box.height))) : 0.5
        };
    };
    if (keep) {
        for (const Plane& plane : planes) {
            if (plane.shapes.items.empty()) {
                continue;
            }
            std::vector<std::string> include;
            std::vector<LayoutHint> hints;
            for (const auto& [ref, shape] : plane.shapes.items) {
                auto id = b.id(ref);
                if (!id) {
                    if (!lookup(ref)) {
                        b.drop("Diagram \"" + plane.name + "\" draws an unknown element " + ref,
                            std::nullopt, "di shape");
                    }
                    continue;
                }
                include.push_back(ref);
                const Box& box = shape.bounds;
                hints.emplace_back(PinAtHint {
                    *id, round2(box.x), round2(box.y), round2(box.width), round2(box.height) });
            }
            for (const auto& [ref, points] : plane.edges.items) {
                auto it = flow_ids.find(ref);
                if (it == flow_ids.end() || points.size() < 2) {
                    continue;
                }
                const Relationship& r = *b.model().relationships.find(it->second);
                auto source_key = b.key_of(r.source.element);
                auto target_key = b.key_of(r.target.element);
                const DiShape* source_shape
                    = plane.shapes.get(source_key ? *source_key : std::string());
                const DiShape* target_shape
                    = plane.shapes.get(target_key ? *target_key : std::string());
                RouteHint route { it->second, { }, std::nullopt, std::nullopt };
                for (std::size_t i = 1; i + 1 < points.size(); ++i) {
                    route.points.push_back({ round2(points[i].x), round2(points[i].y) });
                }
                if (source_shape) {
                    route.exit = relative(source_shape->bounds, points.front());
                }
                if (target_shape) {
                    route.entry = relative(target_shape->bounds, points.back());
                }
                hints.emplace_back(std::move(route));
            }
            if (include.empty()) {
                continue;
            }
            ViewInit view;
            view.algorithm = "fixed";
            view.include = std::move(include);
            view.hints = std::move(hints);
            b.add_view(plane.name, std::move(view));
            ++stats["views"];
        }
    }
    if (stats["views"] == 0 && !b.model().elements.empty()) {
        ViewInit view;
        view.algorithm = "layered";
        view.direction = Direction::Right;
        b.add_view("process", std::move(view));
        ++stats["views"];
        if (keep && planes.empty()) {
            b.note("The file has no diagram interchange; the view is laid out automatically");
        }
    }

    ImportResult r = b.result();
    r.report.stats = std::move(stats.counts);
    return r;
}

} // namespace dd::io
