// DMN import: a decision requirements graph becomes the dmn library's kinds and requirements,
// each DMNDI diagram a fixed view (see docs/decisions/dmn-and-cmmn-import.md).

#include "diadraw/io/dmn.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <utility>

#include "diadraw/base/text.hpp"
#include "omg_di.hpp"

// In a namespace of its own, so that its helpers and omg's are found before those of the other
// importers, which a unity build compiles in the same file.
namespace dd::io::omg::dmn {

namespace {

    /// The dmn library's kind for each DRD element type.
    constexpr std::pair<std::string_view, std::string_view> kKinds[] = {
        { "decision", "decision" },
        { "businessKnowledgeModel", "businessknowledgemodel" },
        { "decisionService", "decisionservice" },
        { "inputData", "inputdata" },
        { "knowledgeSource", "knowledgesource" },
        { "textAnnotation", "annotation" },
        { "group", "group" },
    };

    /// The kind of the dmn library for a type of DMN element, or nothing for one that is not
    /// imported.
    std::optional<std::string_view> kind_for(std::string_view type)
    {
        for (const auto& [t, k] : kKinds) {
            if (t == type) {
                return k;
            }
        }
        return std::nullopt;
    }

    /// Definitions that are not drawn in a DRD, so not reported as left out.
    bool is_non_visual(std::string_view t)
    {
        static constexpr std::string_view kTypes[]
            = { "itemDefinition", "import", "extensionElements", "description", "documentation",
                  "DMNDI", "elementCollection", "performanceIndicator", "organizationUnit" };
        return std::ranges::find(kTypes, t) != std::ranges::end(kTypes);
    }

    /// What a decision's or a business knowledge model's logic is, as DMN names it; empty for none.
    std::string logic_of(const XmlNode& n)
    {
        static constexpr std::string_view kLogic[]
            = { "decisionTable", "literalExpression", "context", "invocation", "relation", "list",
                  "functionDefinition", "conditional", "filter", "for", "every", "some" };
        const XmlNode* holder = &n;
        // A business knowledge model's logic is the body of its encapsulated function.
        if (const XmlNode* fn = n.local_child("encapsulatedLogic")) {
            holder = fn;
        }
        for (const auto& c : holder->children) {
            if (std::ranges::find(kLogic, local_name(c->name)) != std::ranges::end(kLogic)) {
                return std::string(local_name(c->name));
            }
        }
        return holder == &n ? std::string() : "encapsulatedLogic";
    }

    /// A requirement element and what it points at: `informationRequirement` with its
    /// `requiredDecision` or `requiredInput`, and so on.
    struct Requirement {
        std::string_view element;
        std::string_view kind;
        /// The child elements that name what it requires; unused entries are empty.
        std::array<std::string_view, 3> refs;
    };
    constexpr Requirement kRequirements[] = {
        { "informationRequirement", "dmn:information", { "requiredDecision", "requiredInput" } },
        { "knowledgeRequirement", "dmn:knowledge", { "requiredKnowledge", "", "" } },
        { "authorityRequirement", "dmn:authority",
            { "requiredDecision", "requiredInput", "requiredAuthority" } },
    };

    /// The id a DI reference names in this file: `decision1`, or `this:decision1` when the prefix
    /// is bound to the model's own namespace; "" for an element of an imported model, which this
    /// file does not hold.
    std::string own_ref(const XmlNode& definitions, std::string_view qname)
    {
        const auto colon = qname.find(':');
        if (colon == std::string_view::npos) {
            return std::string(qname);
        }
        const std::string* bound = definitions.attr("xmlns:" + std::string(qname.substr(0, colon)));
        const std::string* own = definitions.attr("namespace");
        return bound && own && *bound == *own ? std::string(qname.substr(colon + 1))
                                              : std::string();
    }

} // namespace

ImportResult read(std::string_view xml, bool keep_geometry)
{
    ModelBuilder b;
    ImportStats stats { { { "elements", 0 }, { "relationships", 0 }, { "views", 0 } } };
    const auto finish = [&] {
        ImportResult r = b.result();
        r.report.stats = std::move(stats.counts);
        return r;
    };

    const auto doc = parse_xml(xml);
    const XmlNode* definitions = doc->local_child("definitions");
    if (!definitions) {
        b.drop("Not a DMN file: no <definitions>", std::nullopt, "definitions");
        return finish();
    }
    b.use_library("dmn", "*", "dmn");

    // Every element with an id, so a reference to something the file declares but does not draw
    // is told apart from a broken one.
    std::set<std::string, std::less<>> declared;
    walk_xml(*definitions, [&](const XmlNode& n) {
        if (const std::string* id = n.attr("id"); id && !id->empty()) {
            declared.insert(*id);
        }
    });
    const auto known = [&](std::string_view id) { return declared.contains(id); };

    // ---------------------------------------------------------------- elements
    std::vector<const XmlNode*> services;
    for (const auto& child : definitions->children) {
        const XmlNode& n = *child;
        const std::string type(local_name(n.name));
        if (is_non_visual(type) || type == "association") {
            continue;
        }
        const auto kind = kind_for(type);
        if (!kind) {
            b.drop("<" + type + "> is not imported", std::nullopt, "element " + type);
            continue;
        }
        const std::string id = n.attr_or("id");
        if (id.empty()) {
            b.drop("<" + type + "> without an id", std::nullopt, "element " + type);
            continue;
        }
        ElementInit init;
        init.kind = "dmn:" + std::string(*kind);
        init.name = label_of(
            type == "textAnnotation" ? text_of(n.local_child("text")) : n.attr_or("name"));
        if (type == "group" && init.name.empty()) {
            init.name = label_of(n.attr_or("label"));
        }
        if (const std::string description
            = std::string(js_trim(text_of(n.local_child("description"))));
            !description.empty()) {
            init.description = description;
        }
        Properties props;
        props.set("dmn.id", id);
        init.properties = std::move(props);
        if (type == "decision") {
            if (const std::string q = std::string(js_trim(text_of(n.local_child("question"))));
                !q.empty()) {
                init.facts.push_back(Fact { "question", { q }, FactValueKind::Text });
            }
            if (const std::string a
                = std::string(js_trim(text_of(n.local_child("allowedAnswers"))));
                !a.empty()) {
                init.facts.push_back(Fact { "answers", { a }, FactValueKind::Text });
            }
        }
        b.add_element(id, std::move(init));
        ++stats["elements"];
        ++stats["type:" + type];
        if (type == "decisionService") {
            services.push_back(&n);
        }
        if (type == "decision" || type == "businessKnowledgeModel") {
            if (const std::string logic = logic_of(n); !logic.empty()) {
                b.drop("The logic of "
                        + std::string(type == "decision" ? "decision" : "business knowledge model")
                        + " " + id + " (" + logic + ") is not drawn",
                    std::nullopt, "logic " + logic);
            }
        }
    }

    // A decision service gathers its output and encapsulated decisions, which stay where they are
    // and are `in` it; an encapsulated one says so. Its inputs are what the requirements into its
    // decisions bring, checked once the requirements are drawn.
    const auto refs = [&](const XmlNode& service, std::string_view element) {
        std::vector<std::string> out;
        for (const XmlNode* r : service.local_children(element)) {
            out.push_back(href_id(r->attr_or("href")));
        }
        return out;
    };
    // Each decision's services, in the order the file lists them, and the ones it is an output of:
    // one fact says the role, so a decision that is an output of one service and encapsulated in
    // another is written as an output and reported.
    struct Roles {
        std::string decision;
        std::vector<std::string> services, outputs, encapsulated_in;
    };
    std::vector<Roles> roles; // in the order the file first names each decision
    std::map<std::string, std::size_t, std::less<>> roles_of;
    for (const XmlNode* service : services) {
        const std::string id = service->attr_or("id");
        if (!b.id(id)) {
            continue;
        }
        for (const bool encapsulated : { false, true }) {
            for (auto& member :
                refs(*service, encapsulated ? "encapsulatedDecision" : "outputDecision")) {
                if (!b.has(member)) {
                    b.drop("Decision service " + id + " names " + member + ", which is not drawn",
                        std::nullopt, "decisionService ref");
                    continue;
                }
                auto [at, added] = roles_of.try_emplace(member, roles.size());
                if (added) {
                    roles.push_back({ std::move(member), { }, { }, { } });
                }
                Roles& r = roles[at->second];
                if (std::ranges::find(r.services, id) == r.services.end()) {
                    r.services.push_back(id);
                }
                (encapsulated ? r.encapsulated_in : r.outputs).push_back(id);
            }
        }
    }
    const auto joined = [](const std::vector<std::string>& ids) {
        std::string out;
        for (const auto& id : ids) {
            out += (out.empty() ? "" : ", ") + id;
        }
        return out;
    };
    for (const Roles& r : roles) {
        if (!r.outputs.empty() && !r.encapsulated_in.empty()) {
            b.drop("Decision " + r.decision + " is an output of " + joined(r.outputs)
                    + " and encapsulated in " + joined(r.encapsulated_in)
                    + ", which one fact cannot say: it is written as an output",
                std::nullopt, "decisionService roles");
        }
        b.patch(r.decision, [&](Element& e) {
            for (const std::string& service : r.services) {
                if (const auto group = b.id(service);
                    group && std::ranges::find(e.member_of, *group) == e.member_of.end()) {
                    e.member_of.push_back(*group);
                }
            }
            if (r.outputs.empty()) {
                e.facts.push_back(Fact { "encapsulated", { "true" }, FactValueKind::Word });
            }
        });
    }

    // ---------------------------------------------------------------- requirements
    // A requirement is written in the element that requires: the line runs from what it requires.
    std::map<std::string, RelationshipId, std::less<>> line_ids;
    // DMN 1.1 requirements have no ids: Camunda's DI finds their edges by their two ends.
    std::map<std::pair<std::string, std::string>, RelationshipId> lines_between;
    const auto add_line = [&](const XmlNode& n, const std::string& from, const std::string& to,
                              const std::string& kind) {
        const std::string type(local_name(n.name));
        if (from.empty() || !b.has(from) || !b.has(to)) {
            b.drop(type + " " + n.attr_or("id") + " connects " + (from.empty() ? "?" : from) + " → "
                    + to + ", which are not both drawn elements",
                std::nullopt, "requirement " + type);
            return;
        }
        RelationshipInit init;
        init.kind = kind;
        Properties props;
        if (const std::string id = n.attr_or("id"); !id.empty()) {
            props.set("dmn.id", id);
        }
        init.properties = std::move(props);
        const std::string label = label_of(n.attr_or("name"));
        if (!label.empty()) {
            init.label = label;
        }
        const auto rel = b.add_relationship(from, to, std::move(init));
        if (!rel) {
            return;
        }
        if (const std::string id = n.attr_or("id"); !id.empty()) {
            line_ids[id] = *rel;
        }
        lines_between.emplace(std::pair { from, to }, *rel);
        ++stats["relationships"];
        ++stats["type:" + type];
    };
    for (const auto& child : definitions->children) {
        const XmlNode& n = *child;
        const std::string target = n.attr_or("id");
        for (const Requirement& req : kRequirements) {
            for (const XmlNode* r : n.local_children(req.element)) {
                std::string source;
                for (std::string_view ref : req.refs) {
                    if (!ref.empty()) {
                        if (const XmlNode* to = r->local_child(ref)) {
                            source = href_id(to->attr_or("href"));
                        }
                    }
                }
                add_line(*r, source, target, std::string(req.kind));
            }
        }
        if (local_name(n.name) == "association") {
            const XmlNode* s = n.local_child("sourceRef");
            const XmlNode* t = n.local_child("targetRef");
            if (const std::string dir = n.attr_or("associationDirection");
                !dir.empty() && dir != "None") {
                b.drop("Association " + n.attr_or("id") + "'s direction (" + dir + ") is not drawn",
                    std::nullopt, "associationDirection");
            }
            add_line(n, s ? href_id(s->attr_or("href")) : std::string(),
                t ? href_id(t->attr_or("href")) : std::string(), "dmn:association");
        }
    }

    // A service's listed input that no requirement brings into its decisions would be lost.
    std::set<std::pair<ElementId, ElementId>>
        brought; // (where a line starts, the service it ends in)
    if (!services.empty()) {
        for (const Relationship& r : b.model().relationships) {
            if (const Element* to = b.model().elements.find(r.target.element)) {
                for (const ElementId& group : to->member_of) {
                    brought.emplace(r.source.element, group);
                }
            }
        }
    }
    for (const XmlNode* service : services) {
        const auto service_id = b.id(service->attr_or("id"));
        if (!service_id) {
            continue;
        }
        for (const auto& [element, what] : { std::pair { "inputDecision", "decision" },
                 std::pair { "inputData", "input data" } }) {
            for (const auto& input : refs(*service, element)) {
                const auto from = b.id(input);
                if (from && brought.contains({ *from, *service_id })) {
                    continue;
                }
                b.drop("Decision service " + service->attr_or("id") + " takes " + what + " " + input
                        + " as an input, which no requirement brings to its decisions",
                    std::nullopt, "decisionService input");
            }
        }
    }

    // ---------------------------------------------------------------- diagram interchange
    std::vector<DiDiagram> diagrams;
    bool divider = false;
    for (const XmlNode* dmndi : definitions->local_children("DMNDI")) {
        for (const XmlNode* diagram : dmndi->local_children("DMNDiagram")) {
            DiDiagram d;
            d.name = label_of(diagram->attr_or("name"));
            if (d.name.empty()) {
                d.name = diagram->attr_or("id");
            }
            if (d.name.empty()) {
                d.name = "DRD";
            }
            for (const XmlNode* s : diagram->local_children("DMNShape")) {
                auto bounds = bounds_of(*s);
                // An element of an imported model is named with its prefix (`include1:decision`).
                const std::string written = s->attr_or("dmnElementRef");
                const std::string ref = own_ref(*definitions, written);
                if (ref.empty() && !written.empty()) {
                    b.drop("Diagram \"" + d.name + "\" draws " + written
                            + ", an element of an imported model (its prefix is not this model's "
                              "namespace), which is "
                              "not imported",
                        std::nullopt, "di shape of an imported model");
                }
                if (bounds && !ref.empty()) {
                    d.shapes.push_back({ ref, *bounds });
                }
                divider = divider || s->local_child("DMNDecisionServiceDividerLine");
            }
            for (const XmlNode* e : diagram->local_children("DMNEdge")) {
                if (std::string ref = own_ref(*definitions, e->attr_or("dmnElementRef"));
                    !ref.empty()) {
                    d.edges.push_back({ std::move(ref), { }, { }, waypoints_of(*e) });
                }
            }
            diagrams.push_back(std::move(d));
        }
    }
    // DMN 1.1 has no DI of its own: Camunda's modeler kept the bounds of each element, and the
    // waypoints of the requirements into it, in its extension elements.
    if (diagrams.empty()) {
        DiDiagram d;
        d.name = label_of(definitions->attr_or("name"));
        if (d.name.empty()) {
            d.name = "DRD";
        }
        for (const auto& child : definitions->children) {
            const XmlNode* ext = child->local_child("extensionElements");
            if (!ext) {
                continue;
            }
            const std::string id = child->attr_or("id");
            if (const XmlNode* bounds = ext->local_child("bounds"); bounds && !id.empty()) {
                d.shapes.push_back({ id, bounds_in(*bounds) });
            }
            for (const XmlNode* edge : ext->local_children("edge")) {
                std::vector<Point> points;
                for (const XmlNode* w : edge->local_children("waypoints")) {
                    points.push_back(point_in(*w));
                }
                d.edges.push_back({ { }, href_id(edge->attr_or("source")), id, std::move(points) });
            }
        }
        if (!d.shapes.empty()) {
            diagrams.push_back(std::move(d));
        }
    }
    stats["diagrams"] = static_cast<double>(diagrams.size());

    if (keep_geometry) {
        stats["views"] += add_fixed_views(
            b, diagrams,
            [&](const DiEdge& edge) -> std::optional<RelationshipId> {
                if (auto it = line_ids.find(edge.ref); it != line_ids.end()) {
                    return it->second;
                }
                if (auto it = lines_between.find({ edge.source, edge.target });
                    it != lines_between.end()) {
                    return it->second;
                }
                return std::nullopt;
            },
            known);
        if (divider && stats["views"] > 0) {
            b.note("Decision services are drawn without their divider line; a decision `in` one "
                   "that is not an output "
                   "says `encapsulated true`");
        }
    }
    if (stats["views"] == 0 && !b.model().elements.empty()) {
        ViewInit view;
        view.algorithm = "layered";
        view.direction = Direction::Up;
        b.add_view("DRD", std::move(view));
        ++stats["views"];
        if (keep_geometry && diagrams.empty()) {
            b.note("The file has no diagram interchange; the view is laid out automatically");
        }
    }
    return finish();
}

} // namespace dd::io::omg::dmn

namespace dd::io {

ImportResult import_dmn(std::string_view xml, bool keep_geometry)
{
    return omg::dmn::read(xml, keep_geometry);
}

} // namespace dd::io
