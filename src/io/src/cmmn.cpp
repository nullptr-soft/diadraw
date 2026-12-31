// CMMN import: each case plan model becomes the cmmn library's kinds, its sentries' criteria and
// on parts elements and lines, each CMMNDI diagram a fixed view (see
// docs/decisions/dmn-and-cmmn-import.md).

#include "diadraw/io/cmmn.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"
#include "omg_di.hpp"

// In a namespace of its own, so that its helpers and omg's are found before those of the other
// importers, which a unity build compiles in the same file.
namespace dd::io::omg::cmmn {

namespace {

    /// The cmmn library's kind for each plan item definition type.
    constexpr std::pair<std::string_view, std::string_view> kKinds[] = {
        { "stage", "stage" },
        { "planFragment", "planfragment" },
        { "task", "task" },
        { "humanTask", "humantask" },
        { "processTask", "processtask" },
        { "caseTask", "casetask" },
        { "decisionTask", "decisiontask" },
        { "milestone", "milestone" },
        { "eventListener", "eventlistener" },
        { "timerEventListener", "timereventlistener" },
        { "userEventListener", "usereventlistener" },
    };

    /// The kind of the cmmn library for a type of plan item, or nothing for one that is not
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

    /// Whether the type is a task of any sort.
    bool is_task(std::string_view type)
    {
        return type == "task" || type == "humanTask" || type == "processTask" || type == "caseTask"
            || type == "decisionTask";
    }

    /// CMMN's standard event, as the onpart kind's `event` fact writes it (`manualStart` →
    /// `manualstart`); nothing for one CMMN does not define.
    std::optional<std::string> event_word(std::string_view event)
    {
        static constexpr std::string_view kEvents[] = { "complete", "create", "disable", "enable",
            "exit", "fault", "manualStart", "occur", "parentResume", "parentSuspend", "reactivate",
            "reenable", "resume", "start", "suspend", "terminate", "close", "addChild",
            "addReference", "removeChild", "removeReference", "replace", "update" };
        const std::string_view trimmed = js_trim(event);
        if (std::ranges::find(kEvents, trimmed) == std::ranges::end(kEvents)) {
            return std::nullopt;
        }
        return ascii_lowered(trimmed);
    }

    /// A fact with one word as its value.
    Fact word(std::string name, std::string value)
    {
        return Fact { std::move(name), { std::move(value) }, FactValueKind::Word };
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
        b.drop("Not a CMMN file: no <definitions>", std::nullopt, "definitions");
        return finish();
    }
    b.use_library("cmmn", "*", "cmmn");

    std::map<std::string, const XmlNode*, std::less<>> by_id;
    walk_xml(*definitions, [&](const XmlNode& n) {
        if (const std::string* id = n.attr("id"); id && !id->empty()) {
            by_id[*id] = &n;
        }
    });
    const auto lookup = [&](std::string_view id) -> const XmlNode* {
        auto it = by_id.find(id);
        return it == by_id.end() ? nullptr : it->second;
    };
    const auto known = [&](std::string_view id) { return by_id.contains(id); };

    const auto add = [&](const std::string& id, std::string_view kind, std::string name,
                         const std::optional<std::string>& parent, Facts facts,
                         const XmlNode& source, std::string_view type) {
        ElementInit init;
        init.kind = "cmmn:" + std::string(kind);
        init.name = std::move(name);
        init.parent = parent;
        init.facts = std::move(facts);
        if (const std::string d
            = std::string(js_trim(text_of(source.local_child("documentation"))));
            !d.empty()) {
            init.description = d;
        }
        Properties props;
        props.set("cmmn.id", id);
        init.properties = std::move(props);
        const bool hides_name = kind == "entrycriterion" || kind == "exitcriterion";
        b.add_element(id, std::move(init));
        // A criterion's kind hides its name, so an unnamed one is written without one.
        if (hides_name) {
            b.patch(id, [](Element& e) {
                if (e.name.empty()) {
                    e.name = dsl::local_name(e);
                }
            });
        }
        ++stats["elements"];
        ++stats["type:" + std::string(type)];
    };

    /// The decorators of a plan item: its own item control, else its definition's default control.
    const auto rules_of = [&](const XmlNode& item, const XmlNode& definition) {
        const XmlNode* control = item.local_child("itemControl");
        if (!control) {
            control = definition.local_child("defaultControl");
        }
        Facts facts;
        if (!control) {
            return facts;
        }
        if (control->local_child("requiredRule")) {
            facts.push_back(word("required", "true"));
        }
        if (control->local_child("repetitionRule")) {
            facts.push_back(word("repetition", "true"));
        }
        if (control->local_child("manualActivationRule")) {
            facts.push_back(word("manual", "true"));
        }
        return facts;
    };

    // Criteria wait until every plan item is added, as they sit on one; the lines to them wait for
    // the criteria and the case file items.
    struct Criterion {
        const XmlNode* node;
        std::string on;
        std::optional<std::string> parent;
    };
    std::vector<Criterion> criteria;
    // Human tasks' planning tables: the plan items that are such a task, and the discretionary
    // items its table holds, by the task's definition id.
    std::map<std::string, std::vector<std::string>, std::less<>> items_of_definition;
    std::map<std::string, std::vector<std::string>, std::less<>> planned_by_definition;
    // The stage and plan fragment definitions already laid out, each in the first plan item that
    // uses it: walking one again would only add its criteria and lines twice, and a stage that
    // uses itself would never end.
    std::set<const XmlNode*> walked;
    // The items of a stage that sits in this many others are left out. A stage names what it holds
    // by reference, so a flat file can chain any number of them, and laying each out takes a call
    // of its own.
    constexpr int kMaxStageDepth = 128;

    const auto add_criteria = [&](const XmlNode& item, const std::string& on,
                                  const std::optional<std::string>& parent) {
        for (const auto& c : item.children) {
            if (const std::string_view t = local_name(c->name);
                t == "entryCriterion" || t == "exitCriterion") {
                criteria.push_back({ c.get(), on, parent });
            }
        }
    };

    /// Whether a stage or plan fragment holds anything add_stage would lay out.
    const auto holds_items = [](const XmlNode& stage) {
        return std::ranges::any_of(stage.children, [](const auto& c) {
            const std::string_view t = local_name(c->name);
            return t == "planItem" || t == "planningTable"
                || (t == "humanTask" && c->local_child("planningTable"));
        });
    };

    /// The plan items, discretionary items and their criteria of a stage (or the case plan model),
    /// as children of `parent`. `depth` is how many stages it sits in.
    const auto add_stage
        = [&](auto& self, const XmlNode& stage, const std::string& parent, int depth) -> void {
        const auto add_item = [&](const XmlNode& item, bool discretionary,
                                  const std::string& owner) {
            const std::string id = item.attr_or("id");
            const XmlNode* definition = lookup(item.attr_or("definitionRef"));
            const std::string_view type
                = definition ? local_name(definition->name) : std::string_view();
            const auto kind = kind_for(type);
            if (id.empty() || !definition || !kind) {
                b.drop("<" + std::string(local_name(item.name)) + " id=\"" + id + "\"> "
                        + (definition ? "is a <" + std::string(type) + ">, which is not imported"
                                      : "names no definition the file has"),
                    std::nullopt, "plan item " + std::string(definition ? type : "definitionRef"));
                return;
            }
            Facts facts;
            if (discretionary && (is_task(type) || type == "stage")) {
                facts.push_back(word("discretionary", "true"));
            }
            if (is_task(type) || type == "stage" || type == "milestone") {
                for (auto& f : rules_of(item, *definition)) {
                    // A milestone has no manual activation, so its kind has no such fact.
                    if (!(type == "milestone" && f.name == "manual")) {
                        facts.push_back(std::move(f));
                    }
                }
            }
            if (type == "humanTask" && definition->attr_or("isBlocking") == "false") {
                facts.push_back(word("blocking", "false"));
            }
            if (type == "stage" && definition->attr_or("autoComplete") == "true") {
                facts.push_back(word("autocomplete", "true"));
            }
            std::string name = label_of(item.attr_or("name"));
            if (name.empty()) {
                name = label_of(definition->attr_or("name"));
            }
            add(id, *kind, std::move(name), owner, std::move(facts), *definition, type);
            add_criteria(item, id, owner);
            if (type == "humanTask") {
                items_of_definition[definition->attr_or("id")].push_back(id);
            }
            if (type == "stage" || type == "planFragment") {
                if (walked.contains(definition)) {
                    b.drop("Plan item " + id + " uses " + std::string(type) + " "
                            + definition->attr_or("id")
                            + ", whose items are drawn in the first plan item that uses it",
                        std::nullopt, "plan item definition reused");
                } else if (depth < kMaxStageDepth) {
                    walked.insert(definition);
                    self(self, *definition, id, depth + 1);
                } else if (holds_items(*definition)) {
                    b.drop("Plan item " + id + " sits in " + std::to_string(kMaxStageDepth)
                            + " stages already, so the items of its " + std::string(type)
                            + " are not drawn in it",
                        std::nullopt, "stage nested too deep");
                }
            }
        };
        for (const XmlNode* item : stage.local_children("planItem")) {
            add_item(*item, false, parent);
        }
        // A planning table, and the tables in it, offer their discretionary items to the case
        // worker.
        const auto add_table = [&](auto& table_self, const XmlNode& table, const std::string& owner,
                                   const std::string& planner) -> void {
            for (const XmlNode* item : table.local_children("discretionaryItem")) {
                add_item(*item, true, owner);
                if (!planner.empty()) {
                    planned_by_definition[planner].push_back(item->attr_or("id"));
                }
            }
            for (const XmlNode* inner : table.local_children("planningTable")) {
                table_self(table_self, *inner, owner, planner);
            }
        };
        if (const XmlNode* table = stage.local_child("planningTable")) {
            add_table(add_table, *table, parent, "");
        }
        // A human task's own planning table: its items sit in the stage that holds the task.
        for (const auto& c : stage.children) {
            if (local_name(c->name) == "humanTask") {
                if (const XmlNode* table = c->local_child("planningTable")) {
                    add_table(add_table, *table, parent, c->attr_or("id"));
                }
            }
        }
    };

    const Nodes cases = definitions->local_children("case");
    for (const XmlNode* c : cases) {
        const XmlNode* plan = c->local_child("casePlanModel");
        if (!plan) {
            b.drop("Case " + c->attr_or("id") + " has no case plan model", std::nullopt, "case");
            continue;
        }
        const std::string id = plan->attr_or("id");
        if (id.empty()) {
            b.drop("<casePlanModel> without an id", std::nullopt, "casePlanModel");
            continue;
        }
        std::string name = label_of(plan->attr_or("name"));
        if (name.empty()) {
            name = label_of(c->attr_or("name"));
        }
        Facts facts;
        if (plan->attr_or("autoComplete") == "true") {
            facts.push_back(word("autocomplete", "true"));
        }
        add(id, "caseplan", std::move(name), std::nullopt, std::move(facts), *plan,
            "casePlanModel");
        add_criteria(*plan, id, std::nullopt);
        walked.insert(plan);
        add_stage(add_stage, *plan, id, 0);
        // The case file's items, which the plan's sentries can listen to; at the top, as they are
        // the case's, not its plan's.
        if (const XmlNode* file = c->local_child("caseFileModel")) {
            const auto add_items = [&](auto& self, const XmlNode& holder) -> void {
                for (const XmlNode* item : holder.local_children("caseFileItem")) {
                    const std::string item_id = item->attr_or("id");
                    if (item_id.empty()) {
                        continue;
                    }
                    add(item_id, "casefileitem", label_of(item->attr_or("name")), std::nullopt, { },
                        *item, "caseFileItem");
                    if (const XmlNode* children = item->local_child("children")) {
                        self(self, *children);
                    }
                }
            };
            add_items(add_items, *file);
        }
    }
    if (cases.empty()) {
        b.drop("The file has no <case>", std::nullopt, "case");
    }

    // ---------------------------------------------------------------- criteria and on parts
    std::map<std::string, RelationshipId, std::less<>> line_ids;
    std::map<std::pair<std::string, std::string>, RelationshipId> lines_between;
    const auto add_line
        = [&](const std::string& from, const std::string& to, const std::string& kind,
              const std::string& id, Facts facts, std::string_view type) {
              if (!b.has(from) || !b.has(to)) {
                  b.drop(std::string(type) + " " + id + " connects " + from + " → " + to
                          + ", which are not both drawn elements",
                      std::nullopt, std::string(type));
                  return;
              }
              RelationshipInit init;
              init.kind = kind;
              init.facts = std::move(facts);
              if (!id.empty()) {
                  Properties props;
                  props.set("cmmn.id", id);
                  init.properties = std::move(props);
              }
              const auto rel = b.add_relationship(from, to, std::move(init));
              if (!rel) {
                  return;
              }
              if (!id.empty()) {
                  line_ids.emplace(id + "\n" + to, *rel);
              }
              lines_between.emplace(std::pair { from, to }, *rel);
              ++stats["relationships"];
              ++stats["type:" + std::string(type)];
          };

    // On parts wait for every criterion, as one can listen to another's exit criterion.
    struct OnPart {
        std::string source, target;
        const XmlNode* node;
        Facts facts;
    };
    std::vector<OnPart> on_parts;
    for (const Criterion& c : criteria) {
        const XmlNode& n = *c.node;
        const std::string id = n.attr_or("id");
        const bool entry = local_name(n.name) == "entryCriterion";
        if (id.empty()) {
            b.drop("<" + std::string(local_name(n.name)) + "> without an id", std::nullopt,
                std::string(local_name(n.name)));
            continue;
        }
        const XmlNode* sentry = lookup(n.attr_or("sentryRef"));
        Facts facts;
        if (sentry) {
            if (const XmlNode* if_part = sentry->local_child("ifPart")) {
                if (const std::string condition
                    = std::string(js_trim(text_of(if_part->local_child("condition"))));
                    !condition.empty()) {
                    facts.push_back(Fact { "condition", { condition }, FactValueKind::Text });
                }
            }
        }
        add(id, entry ? "entrycriterion" : "exitcriterion", label_of(n.attr_or("name")), c.parent,
            std::move(facts), n, local_name(n.name));
        if (const auto on = b.id(c.on)) {
            b.patch(id, [&](Element& e) { e.on = *on; });
        }
        if (!sentry) {
            // A criterion may wait for a sentry to be written; one that names a missing one is
            // reported.
            if (const std::string ref = n.attr_or("sentryRef"); !ref.empty()) {
                b.drop(
                    "Criterion " + id + " names sentry " + ref + ", which the file does not have",
                    std::nullopt, "sentryRef");
            }
            continue;
        }
        for (const auto& part : sentry->children) {
            const std::string_view type = local_name(part->name);
            if (type != "planItemOnPart" && type != "caseFileItemOnPart") {
                continue;
            }
            Facts line_facts;
            const std::string event = text_of(part->local_child("standardEvent"));
            if (auto w = event_word(event)) {
                line_facts.push_back(word("event", *w));
            } else if (!js_trim(event).empty()) {
                b.drop("On part " + part->attr_or("id") + " listens for \""
                        + std::string(js_trim(event)) + "\", which is no standard event",
                    std::nullopt, "standardEvent");
            }
            // An on part can listen to an exit criterion of its plan item rather than to the item.
            std::string source = part->attr_or("exitCriterionRef");
            if (source.empty()) {
                source = part->attr_or("sourceRef");
            }
            on_parts.push_back({ std::move(source), id, part.get(), std::move(line_facts) });
        }
    }
    for (auto& [source, target, node, facts] : on_parts) {
        add_line(source, target, "cmmn:onpart", node->attr_or("id"), std::move(facts),
            local_name(node->name));
    }

    // A human task's planning table: a line from each plan item of the task to each item it offers.
    for (const auto& [definition, planned] : planned_by_definition) {
        if (auto items = items_of_definition.find(definition); items != items_of_definition.end()) {
            for (const auto& from : items->second) {
                for (const auto& to : planned) {
                    add_line(from, to, "cmmn:planning", "", { }, "planningTable");
                }
            }
        }
    }

    // ---------------------------------------------------------------- artifacts
    for (const auto& child : definitions->children) {
        const XmlNode& n = *child;
        const std::string_view type = local_name(n.name);
        if (type == "textAnnotation") {
            const std::string id = n.attr_or("id");
            if (!id.empty()) {
                add(id, "annotation", label_of(text_of(n.local_child("text"))), std::nullopt, { },
                    n, type);
            }
        }
    }
    for (const auto& child : definitions->children) {
        if (local_name(child->name) == "association") {
            if (const std::string direction = child->attr_or("associationDirection");
                !direction.empty() && direction != "None") {
                b.drop("Association " + child->attr_or("id") + " points " + direction
                        + ", which the cmmn library's association does not draw",
                    std::nullopt, "associationDirection");
            }
            add_line(child->attr_or("sourceRef"), child->attr_or("targetRef"), "cmmn:association",
                child->attr_or("id"), { }, "association");
        }
    }
    for (const auto& child : definitions->children) {
        const std::string_view type = local_name(child->name);
        static constexpr std::string_view kQuiet[] = { "case", "textAnnotation", "association",
            "CMMNDI", "extensionElements", "documentation", "import", "caseFileItemDefinition",
            "process", "decision", "relationship" };
        if (std::ranges::find(kQuiet, type) == std::ranges::end(kQuiet)) {
            b.drop("<" + std::string(type) + "> is not imported", std::nullopt,
                "element " + std::string(type));
        }
    }

    // ---------------------------------------------------------------- diagram interchange
    std::vector<DiDiagram> diagrams;
    for (const XmlNode* cmmndi : definitions->local_children("CMMNDI")) {
        for (const XmlNode* diagram : cmmndi->local_children("CMMNDiagram")) {
            DiDiagram d;
            d.name = label_of(diagram->attr_or("name"));
            if (d.name.empty()) {
                d.name = diagram->attr_or("id");
            }
            if (d.name.empty()) {
                d.name = "Case";
            }
            for (const XmlNode* s : diagram->local_children("CMMNShape")) {
                if (auto bounds = bounds_of(*s)) {
                    d.shapes.push_back({ s->attr_or("cmmnElementRef"), *bounds });
                }
            }
            for (const XmlNode* e : diagram->local_children("CMMNEdge")) {
                d.edges.push_back(
                    { e->attr_or("cmmnElementRef"), e->attr_or("sourceCMMNElementRef"),
                        e->attr_or("targetCMMNElementRef"), waypoints_of(*e) });
            }
            diagrams.push_back(std::move(d));
        }
    }
    stats["diagrams"] = static_cast<double>(diagrams.size());

    if (keep_geometry) {
        stats["views"] += add_fixed_views(
            b, diagrams,
            [&](const DiEdge& edge) -> std::optional<RelationshipId> {
                // An on part's sentry may guard several criteria: the edge's target says which
                // line.
                if (!edge.ref.empty()) {
                    if (auto it = line_ids.find(edge.ref + "\n" + edge.target);
                        it != line_ids.end()) {
                        return it->second;
                    }
                }
                if (!edge.ref.empty()) {
                    // Else the first line of that on part: the keys are sorted, so one search finds
                    // it.
                    const std::string prefix = edge.ref + "\n";
                    if (auto it = line_ids.lower_bound(prefix);
                        it != line_ids.end() && it->first.starts_with(prefix)) {
                        return it->second;
                    }
                }
                if (auto it = lines_between.find({ edge.source, edge.target });
                    it != lines_between.end()) {
                    return it->second;
                }
                return std::nullopt;
            },
            known);
    }
    if (stats["views"] == 0 && !b.model().elements.empty()) {
        ViewInit view;
        view.algorithm = "layered";
        view.direction = Direction::Right;
        b.add_view("Case", std::move(view));
        ++stats["views"];
        if (keep_geometry && diagrams.empty()) {
            b.note("The file has no diagram interchange; the view is laid out automatically");
        }
    }
    return finish();
}

} // namespace dd::io::omg::cmmn

namespace dd::io {

ImportResult import_cmmn(std::string_view xml, bool keep_geometry)
{
    return omg::cmmn::read(xml, keep_geometry);
}

} // namespace dd::io
