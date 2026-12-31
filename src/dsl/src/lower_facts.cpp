// The lowering of a text (lowering.hpp), phase by phase. Facts and props: the fact clauses of
// elements and lines checked against what their kinds declare, and the props that are facts (BPMN's
// among them).

#include "lowering.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "diadraw/library/line_rows.hpp"

namespace dd::dsl::lowering {

void Lowering::prop(const Node& node, Properties& into, const Node& decl, bool on_line)
{
    auto strings = node.all(NodeType::String);
    if (strings.size() < 2) {
        return;
    }
    std::string key = unquote(text(*strings[0]));
    std::string value = unquote(text(*strings[1]));
    if (auto clause = member_clause_for(key, value, decl, on_line)) {
        report(
            Severity::Error, span(node), "\"" + key + "\" is written as a clause now: " + *clause);
        return;
    }
    if (auto message = bpmn_fact_for(key, value, on_line)) {
        // Whether the element's kind has the fact is known once every kind is declared.
        if (!on_line && bpmn_element_fact(key)) {
            pending_bpmn_props_.push_back(
                { span(node), key, value, &decl, std::move(*message), false });
        } else {
            report(Severity::Error, span(node), *message);
        }
        return;
    }
    // A BPMN attribute of the schema in either spelling, and the BPMN type of an element, are
    // checked against the kind. A vendor's attribute (camunda:assignee) is never reported, and an
    // unprefixed `bpmn.id` always holds, so neither is queued.
    const bool kept = key.starts_with("bpmn.attr.");
    if ((!on_line && key == "bpmn.element")
        || (key != "bpmn.id" && key.starts_with("bpmn.")
            && library::bpmn_standard_attribute(std::string_view(key).substr(kept ? 10 : 5)))) {
        pending_bpmn_props_.push_back({ span(node), key, value, &decl, "", on_line });
    }
    if (into.find(key)) {
        report(Severity::Warning, span(node),
            "`prop " + quote(key) + "` is already set here; the last one wins");
    }
    into.set(std::move(key), std::move(value));
}

std::optional<std::string_view> Lowering::bpmn_element_fact(std::string_view key)
{
    constexpr std::pair<std::string_view, std::string_view> kFacts[] = { { "bpmn.loop", "loop" },
        { "bpmn.loopType", "loop" }, { "bpmn.eventDefinitions", "trigger" },
        { "bpmn.parallelMultiple", "trigger" }, { "bpmn.isInterrupting", "interrupting" },
        { "bpmn.cancelActivity", "interrupting" }, { "bpmn.isForCompensation", "compensation" },
        { "bpmn.instantiate", "instantiate" }, { "bpmn.eventGatewayType", "parallel" },
        { "bpmn.isCollection", "collection" }, { "bpmn.initiatingParticipantRef", "initiator" },
        { "bpmn.triggeredByEvent", "kind" } };
    for (const auto& [k, fact] : kFacts) {
        if (k == key) {
            return fact;
        }
    }
    return std::nullopt;
}

std::string Lowering::bpmn_alias() const
{
    return library_alias(result_.model, "bpmn").value_or("bpmn");
}

std::optional<std::string> Lowering::bpmn_kind_of(
    std::string_view lineage_root, std::string_view alias)
{
    const auto dot = lineage_root.find(':');
    if (dot == std::string_view::npos || lineage_root.substr(0, dot) != alias) {
        return std::nullopt;
    }
    return std::string(lineage_root.substr(dot + 1));
}

void Lowering::check_bpmn_lines_on_lines()
{
    const auto& uses = result_.model.libraries;
    if (!uses) {
        return;
    }
    const auto use = std::ranges::find(*uses, "bpmn", &LibraryUse::name);
    if (use == uses->end()) {
        return;
    }
    const std::string& alias = use->alias;
    for (const Relationship& r : model().relationships) {
        if (!r.kind || (!r.source.relationship && !r.target.relationship)) {
            continue;
        }
        const auto kind = bpmn_kind_of(relationship_kind_root(model().kinds, *r.kind), alias);
        if (!kind || *kind == "association") {
            continue;
        }
        auto source = result_.source_map.relationships.find(r.id);
        if (source == result_.source_map.relationships.end()) {
            continue;
        }
        report(Severity::Warning, source->second.arrow,
            "Only an association ends on a line in BPMN, and the export writes this line as one: "
            "write -["
                + alias + ":association]->");
    }
}

void Lowering::check_uml_interface_lines()
{
    const auto& uses = result_.model.libraries;
    if (!uses) {
        return;
    }
    const auto use = std::ranges::find(*uses, "uml", &LibraryUse::name);
    if (use == uses->end()) {
        return;
    }
    const std::string& alias = use->alias;
    const std::string provides = alias + ":provides", requires_it = alias + ":requires";
    const std::string interface = alias + ":interface";
    for (const Relationship& r : model().relationships) {
        if (!r.kind) {
            continue;
        }
        const std::string root = relationship_kind_root(model().kinds, *r.kind);
        if (root != provides && root != requires_it) {
            continue;
        }
        std::string what;
        if (r.target.relationship) {
            what = "the line " + *r.target.relationship;
        } else {
            const Element* target = model().elements.find(r.target.element);
            if (!target || kind_root(model().kinds, target->kind) == interface) {
                continue;
            }
            what = r.target.element;
        }
        auto source = result_.source_map.relationships.find(r.id);
        if (source == result_.source_map.relationships.end()) {
            continue;
        }
        const bool provided = root == provides;
        report(Severity::Warning, source->second.arrow,
            "A -[" + *r.kind + "]-> line ends at the interface it "
                + (provided ? "provides" : "requires") + ", drawn as a "
                + (provided ? "ball" : "socket") + " there, but " + what
                + " is not one: end it at a " + interface);
    }
}

void Lowering::check_written_names()
{
    if (with_members_.empty()) {
        return;
    }
    const auto names = library::unjoined_names(model(), fact_library_lookup(), fact_kind_bases());
    if (names.empty()) {
        return;
    }
    const std::map<std::string_view, const Node*> declared(
        with_members_.begin(), with_members_.end());
    // Where each name of the element at hand is written first, by its compartment.
    std::map<std::pair<std::string, std::string>, const Node*> written;
    const ElementId* in = nullptr;
    for (const library::UnjoinedName& n : names) {
        if (!in || *in != n.element) {
            in = &n.element;
            written.clear();
            if (const auto node = declared.find(n.element); node != declared.end()) {
                for (const Node& c : node->second->children) {
                    if (c.type == NodeType::Member && c.last_child() != c.first_child()) {
                        written.try_emplace(
                            { std::string(text(*c.first_child())), unquote(text(*c.last_child())) },
                            c.last_child());
                    }
                }
            }
        }
        const auto at = written.find({ n.compartment, n.name });
        const Element* element = model().elements.find(n.element);
        const Element* target = model().elements.find(n.target);
        if (at == written.end() || !element || !target) {
            continue;
        }
        const std::string kind = kind_root(model().kinds, target->kind);
        const std::string what = kind.substr(kind.find(':') + 1);
        report(Severity::Warning, span(*at->second),
            "\"" + row_text(n.name) + "\" is "
                + (std::string_view("aeiou").find(what[0]) != std::string_view::npos ? "an " : "a ")
                + what + " here, but "
                + row_text(element->name.empty() ? element->id : element->name) + " has no "
                + n.line + " line to it: write " + n.element + " -[" + n.line + "]-> " + n.target);
    }
}

void Lowering::resolve_bpmn_props()
{
    if (pending_bpmn_props_.empty()) {
        return;
    }
    const library::LibraryLookup lookup = fact_library_lookup();
    const KindBaseResolver bases = fact_kind_bases();
    const std::string alias = bpmn_alias();
    auto bpmn_kind
        = [&](const std::string& lineage_root) { return bpmn_kind_of(lineage_root, alias); };
    // The kind as written, and the bpmn library's kind it is built on, if any, of the declaration
    // last seen: its keys are queued together, so these are worked out once for each.
    const Node* seen = nullptr;
    std::string written;
    std::optional<std::string> kind;
    std::optional<std::string_view> type; // the BPMN type the export writes, if known
    std::optional<std::string> element_prop; // what `type` may view
    for (const auto& p : pending_bpmn_props_) {
        const std::string said = "\"" + p.key + "\" ";
        const bool kept = p.key.starts_with("bpmn.attr.");
        const std::string name = p.key.substr(kept ? 10 : 5);
        if (p.decl != seen) {
            seen = p.decl;
            written.clear();
            kind.reset();
            type.reset();
            element_prop.reset();
            if (p.on_line) {
                const Node* arrow = p.decl->child(NodeType::Arrow);
                const Node* kind_node = arrow ? arrow->child(NodeType::QualifiedName) : nullptr;
                if (kind_node) {
                    kind = bpmn_kind(relationship_kind_root(model().kinds, kind_text(*kind_node)));
                }
                // A data association's type (input or output) no rule here needs.
                if (kind == "association") {
                    type = "association";
                } else if (kind == "messageflow") {
                    type = "messageFlow";
                } else if (kind == "conversationlink") {
                    type = "conversationLink";
                }
            } else {
                const Node* kind_node = p.decl->child(NodeType::ElementKind);
                written = kind_node ? kind_text(*kind_node) : std::string();
                const auto lineage = kind_lineage(model().kinds, written, bases);
                for (const auto& k : lineage) {
                    if (k.find(':') != std::string::npos) {
                        kind = bpmn_kind(k);
                        break;
                    }
                }
                // The type the export writes: the kind's, or the one of its types `bpmn.element`
                // names; for a kind from no library, the one the name of the kind it is declared on
                // reads as.
                element_prop = prop_value(*p.decl, "bpmn.element");
                if (kind) {
                    type = library::bpmn_written_type(
                        *kind, element_prop ? *element_prop : std::string_view());
                } else {
                    type = library::bpmn_type_for_generic_kind(
                        lineage.empty() ? written : lineage.back());
                }
            }
        }
        const std::string property = "bpmn." + name;
        // An attribute the export writes itself: the property it reads, or what the item says.
        const auto writes = library::bpmn_export_writes(type, p.on_line, name);
        if (writes == library::BpmnExportWrites::Itself
            || (kept && writes == library::BpmnExportWrites::FromProperty)) {
            std::string instead = "remove it";
            const bool labelled = p.decl->child(NodeType::Label) != nullptr;
            if (writes == library::BpmnExportWrites::FromProperty && !prop_value(*p.decl, property)
                && !(name == "messageRef" && has_fact(*p.decl, "message"))) {
                instead = "write prop \"" + property + "\" " + quote(p.value);
            } else if (name == "name" && p.on_line && !labelled
                && type) { // a line whose type is known
                instead = "write it as the line's label";
            } else if (name == "name" && !p.on_line && !labelled && p.decl->child(NodeType::Name)) {
                instead
                    = "write it as the name: " + std::string(text(*p.decl->child(NodeType::Name)))
                    + " = " + (written.empty() ? std::string() : written + " ") + quote(p.value);
            }
            report(
                Severity::Error, p.at, said + "is what the BPMN export writes itself: " + instead);
            continue;
        }
        // A message flow's message fact is its messageRef.
        if (!kept && name == "messageRef" && kind == "messageflow"
            && has_fact(*p.decl, "message")) {
            report(Severity::Error, p.at, said + "is what the message fact says: remove it");
            continue;
        }
        // Any other BPMN attribute the export writes back from the import's `bpmn.<name>` has that
        // one spelling.
        if (kept && library::bpmn_written_back(type, p.on_line, name)) {
            report(Severity::Error, p.at,
                said + "is a BPMN attribute, which the BPMN import writes as prop \"" + property
                    + "\": "
                    + (prop_value(*p.decl, property)
                            ? std::string("remove it")
                            : "write prop \"" + property + "\" " + quote(p.value)));
            continue;
        }
        // Where the export reads the key for something else, the attribute is kept as written: a
        // task's isExecutable (a pool's is its process's), an event's messageRef without a message
        // trigger (with one, it is the message definition's).
        // A line is never a pool, whatever type it is written as.
        if (!kept
            && ((name == "isExecutable" && (!type || *type != "participant"))
                || (name == "messageRef" && type && type->ends_with("Event")
                    && !triggers_message(*p.decl)))) {
            // An event of a bpmn kind that writes no trigger (or `none`) has none in BPMN, though
            // its kind may draw one; a kind from no library has no trigger fact to write.
            const bool untriggered = name == "messageRef" && kind
                && fact_text(*p.decl, "trigger").value_or("none") == "none";
            report(Severity::Error, p.at,
                said + "is read only "
                    + (name == "isExecutable"
                            ? std::string("on a pool, as its process's")
                            : std::string("with a message trigger, as its definition's"))
                    + ": write "
                    + (untriggered ? std::string("trigger message, or ") : std::string())
                    + "prop \"bpmn.attr." + name + "\" " + quote(p.value));
            continue;
        }
        if (!kept && p.key != "bpmn.element" && !bpmn_element_fact(p.key)) {
            continue;
        }
        const std::string a_kind = kind ? "a " + alias + ':' + *kind : std::string();
        if (p.key == "bpmn.element") {
            if (p.value.empty()) {
                continue;
            }
            auto is = library::bpmn_kind_for_type(p.value);
            const Node* name_node = p.decl->child(NodeType::Name);
            if (!kind) {
                report(Severity::Warning, p.at,
                    said + "is read only on a kind of the bpmn library: "
                        + (is && name_node ? "write " + std::string(text(*name_node)) + " as a "
                                    + alias + ':' + std::string(*is)
                                           : std::string("remove it")));
            } else if (type != std::string_view(p.value)) {
                report(Severity::Warning, p.at,
                    said + "says a " + p.value + ", which " + a_kind
                        + " is not: the BPMN export writes "
                        + std::string(type.value_or("its own type")) + "; remove it");
            }
            continue;
        }
        if (kept) {
            // Kept as written unless the kind's facts say it on its type.
            if (!kind || !type || !library::bpmn_fact_attribute(*type, name)) {
                continue; // only a bpmn kind has facts
            }
            if (kind == "eventsubprocess" && name == "triggeredByEvent") {
                report(Severity::Error, p.at,
                    said + "is the kind now, and this is " + a_kind + ": remove it");
                continue;
            }
            auto message = bpmn_fact_for("bpmn." + name, p.value, p.on_line, p.key);
            report(Severity::Error, p.at,
                message ? *message : said + "is a fact of " + a_kind + " now: remove it");
            continue;
        }
        // A retired key of an element: its fact or kind, where the element's kind has it.
        const std::string_view fact = *bpmn_element_fact(p.key);
        bool holds = false;
        if (kind && fact == "kind") {
            holds = *kind == "subprocess" || *kind == "eventsubprocess";
        } else if (kind) {
            const auto specs = library::element_fact_specs(model().kinds, written, lookup, bases);
            holds = find_fact_spec(specs, fact) != nullptr;
        }
        if (kind == "eventsubprocess" && fact == "kind") {
            report(Severity::Error, p.at,
                said + "is the kind now, and this is " + a_kind + ": remove it");
        } else if (!kind || holds) {
            report(Severity::Error, p.at, p.message);
        } else if (name == "triggeredByEvent"
            && (kind == "adhocsubprocess" || kind == "transaction") && p.value == "true") {
            report(Severity::Error, p.at,
                said + "is the kind of a sub-process now, and " + a_kind
                    + " is not one: keep the attribute as prop \"bpmn.attr.triggeredByEvent\" "
                      "\"true\"");
        } else {
            report(Severity::Error, p.at,
                said + "is "
                    + (fact == "kind"
                            ? std::string("the kind of a sub-process now, and ") + a_kind
                                + " is not one"
                            : "the " + std::string(fact) + " fact now, and " + a_kind + " has none")
                    + ": remove it");
        }
    }
}

std::optional<std::string> Lowering::bpmn_fact_for(
    std::string_view key, std::string_view value, bool on_line, std::string_view shown) const
{
    // `shown` is the key as written, when it differs: a kept `bpmn.attr.<name>`.
    // Every key answered here is a retired one: anything else returns before allocating.
    if (!key.starts_with("bpmn.") || !library::is_bpmn_retired_property(key.substr(5))) {
        return std::nullopt;
    }
    const std::string said = "\"" + std::string(shown.empty() ? key : shown) + "\" ";
    // A kind of the bpmn library, by the document's alias for it.
    const std::string alias = bpmn_alias();
    auto bpmn = [&](std::string_view kind) { return alias + ':' + std::string(kind); };
    // The error for a key that `fact` replaced, a fact of a line (`of_line`) or of an element:
    // what to write for this value; for the fact's default, nothing; for a value the key never
    // took, the clauses that can be written (`choices`).
    auto fact_error = [&](std::string_view fact, bool of_line, std::optional<std::string> written,
                          bool is_default, std::string_view choices) -> std::string {
        std::string is = said + "is the " + std::string(fact) + " fact ";
        if (of_line && !on_line) {
            return is + "of a line now, not of an element: remove it";
        }
        if (!of_line && on_line) {
            return is + "of an element now, not of a line: remove it";
        }
        if (written) {
            return is + "now: write " + *written;
        }
        if (is_default) {
            return is + "now, and this is its default: remove it";
        }
        return is + "now: write " + std::string(choices) + ", or nothing for its default";
    };
    // A key with two values: `on` is the fact written as `written`, `off` its default.
    auto flag = [&](std::string_view fact, bool of_line, std::string_view on, std::string_view off,
                    std::string_view written) {
        return fact_error(fact, of_line,
            value == on ? std::optional<std::string>(written) : std::nullopt, value == off,
            written);
    };
    constexpr std::string_view kLoops = "loop standard, loop parallel or loop sequential";
    if (key == "bpmn.loop") {
        bool known = value == "standard" || value == "parallel" || value == "sequential";
        return fact_error("loop", false,
            known ? std::optional("loop " + std::string(value)) : std::nullopt, value == "none",
            kLoops);
    }
    if (key == "bpmn.loopType") {
        auto loop = library::bpmn_loop_for_loop_type(value);
        return fact_error("loop", false,
            loop ? std::optional("loop " + std::string(*loop)) : std::nullopt, value == "None",
            kLoops);
    }
    if (key == "bpmn.eventDefinitions") {
        // `timerEventDefinition#t,messageEventDefinition` → the triggers it lists, and their ids.
        std::string triggers, ids;
        std::size_t count = 0;
        bool any_id = false;
        for (std::size_t start = 0; start < value.size();) {
            auto end = value.find(',', start);
            if (end == std::string_view::npos) {
                end = value.size();
            }
            auto definition = trim(value.substr(start, end - start));
            start = end + 1;
            auto hash = definition.find('#');
            auto trigger = library::bpmn_trigger(definition.substr(0, hash));
            if (!trigger) {
                continue;
            }
            triggers += (count ? "," : "") + std::string(*trigger);
            ids += (count ? "," : "")
                + std::string(hash == std::string_view::npos ? "" : definition.substr(hash + 1));
            any_id = any_id || hash != std::string_view::npos;
            ++count;
        }
        std::string written = count == 1
            ? "trigger " + triggers
            : "trigger multiple prop \"bpmn.triggers\" " + quote(triggers);
        if (any_id) {
            written += " prop \"bpmn.definitionIds\" " + quote(ids);
        }
        return fact_error("trigger", false, count ? std::optional(written) : std::nullopt, false,
            "trigger and what the event waits for or sends (message, timer, signal, …)");
    }
    if (key == "bpmn.parallelMultiple") {
        return flag("trigger", false, "true", "false", "trigger parallelmultiple");
    }
    if (key == "bpmn.isInterrupting" || key == "bpmn.cancelActivity") {
        return flag("interrupting", false, "false", "true", "interrupting false");
    }
    if (key == "bpmn.isForCompensation") {
        return flag("compensation", false, "true", "false", "compensation true");
    }
    if (key == "bpmn.instantiate") {
        return flag("instantiate", false, "true", "false", "instantiate true");
    }
    if (key == "bpmn.eventGatewayType") {
        return flag("parallel", false, "Parallel", "Exclusive", "parallel true");
    }
    if (key == "bpmn.isCollection") {
        return flag("collection", false, "true", "false", "collection true");
    }
    if (key == "bpmn.initiatingParticipantRef") {
        return fact_error("initiator", false,
            is_dotted_name(value) ? std::optional("initiator " + std::string(value)) : std::nullopt,
            false, "initiator and the name of the pool that starts it");
    }
    if (key == "bpmn.triggeredByEvent") {
        if (on_line) {
            return said + "is the " + bpmn("eventsubprocess")
                + " kind now, not a line's: remove it";
        }
        return value == "true"
            ? said + "is the kind now: write the sub-process as a " + bpmn("eventsubprocess")
            : said + "is the kind now, and a " + bpmn("subprocess")
                + " is not triggered by an event: remove it";
    }
    if (key == "bpmn.default") {
        return on_line ? said + "names the default line now, which says default true: remove it"
                       : said
                + "is the default fact of the line it names now: write default true on that line";
    }
    if (key == "bpmn.isDefault") {
        return flag("default", true, "true", "false", "default true");
    }
    if (key == "bpmn.condition" && on_line) {
        return fact_error("condition", true, "condition " + quote(std::string(value)), false, "");
    }
    if (key == "bpmn.associationDirection") {
        std::optional<std::string> towards = value == "One"
            ? std::optional<std::string>("towards target")
            : value == "Both" ? std::optional<std::string>("towards both")
                              : std::nullopt;
        return fact_error(
            "towards", true, towards, value == "None", "towards target or towards both");
    }
    if (key == "bpmn.type") {
        std::string_view type = value.substr(value.starts_with("bpmn:") ? 5 : 0);
        if (on_line) {
            std::string_view kind;
            if (type == "messageFlow") {
                kind = "messageflow";
            } else if (type == "association") {
                kind = "association";
            } else if (type == "dataInputAssociation" || type == "dataOutputAssociation") {
                kind = "dataassociation";
            } else if (type == "conversationLink") {
                kind = "conversationlink";
            }
            if (type == "sequenceFlow") {
                return said
                    + "is the line's kind now, and a plain -> is a sequence flow: remove it";
            }
            if (!kind.empty()) {
                return said + "is the line's kind now: write the line as -[" + bpmn(kind) + "]->";
            }
            return said + "is the line's kind now: write -[" + bpmn("messageflow") + "]->, -["
                + bpmn("association") + "]->, -[" + bpmn("dataassociation") + "]-> or -["
                + bpmn("conversationlink") + "]->, or a plain -> for a sequence flow";
        }
        if (auto kind = library::bpmn_kind_for_type(type)) {
            return said + "is the element's kind now: write it as a " + bpmn(*kind);
        }
        return said + "is the element's kind now: write it as the bpmn kind it is ("
            + bpmn("usertask") + ", " + bpmn("start") + ", " + bpmn("exclusive") + "…)";
    }
    // Every retired key has its message above; a new one gets this until it does.
    if (key != "bpmn.condition") {
        return said + "is a kind or fact of the bpmn library now: remove it";
    }
    return std::nullopt;
}

std::optional<std::string> Lowering::prop_value(const Node& decl, std::string_view key) const
{
    std::optional<std::string> out;
    for (const auto& c : decl.children) {
        if (c.type != NodeType::Prop) {
            continue;
        }
        auto strings = c.all(NodeType::String);
        if (strings.size() >= 2 && unquote(text(*strings[0])) == key) {
            out = unquote(text(*strings[1]));
        }
    }
    return out;
}

std::string Lowering::ends_spelling(
    const std::optional<std::string>& source, const std::optional<std::string>& target)
{
    std::string out;
    for (const auto& [word, value] :
        { std::pair { "source", &source }, std::pair { "target", &target } }) {
        if (!*value || (*value)->empty()) {
            continue;
        }
        if (!out.empty()) {
            out += ' ';
        }
        out += std::string(word) + " multiplicity " + quote(**value);
    }
    return out.empty() ? "source multiplicity \"…\" target multiplicity \"…\"" : out;
}

bool Lowering::triggers_message(const Node& decl) const
{
    if (auto trigger = fact_text(decl, "trigger")) {
        if (*trigger == "message") {
            return true;
        }
        if (trigger != "multiple" && trigger != "parallelmultiple") {
            return false;
        }
        auto listed = prop_value(decl, "bpmn.triggers");
        if (!listed || listed->empty()) {
            return true;
        }
        for (std::string_view rest = *listed; !rest.empty();) {
            const auto comma = rest.find(',');
            if (rest.substr(0, comma) == "message") {
                return true;
            }
            rest = comma == std::string_view::npos ? std::string_view() : rest.substr(comma + 1);
        }
    }
    return false;
}

std::optional<std::string> Lowering::fact_text(const Node& decl, std::string_view name) const
{
    for (const auto& c : decl.children) {
        const Node* n = c.type == NodeType::Fact ? c.child(NodeType::Name) : nullptr;
        const Node* value = n ? c.last_child() : nullptr;
        if (!value || value == n || text(*n) != name) {
            continue;
        }
        return value->type == NodeType::String ? unquote(text(*value)) : std::string(text(*value));
    }
    return std::nullopt;
}

bool Lowering::has_fact(const Node& decl, std::string_view name) const
{
    for (const auto& c : decl.children) {
        if (const Node* n = c.type == NodeType::Fact ? c.child(NodeType::Name) : nullptr;
            n && text(*n) == name) {
            return true;
        }
    }
    return false;
}

std::optional<std::string> Lowering::member_clause_for(
    std::string_view key, std::string_view value, const Node& decl, bool on_line) const
{
    auto members = [&](std::string_view word) {
        std::string out;
        for (std::size_t start = 0; start <= value.size();) {
            auto end = value.find('\n', start);
            if (end == std::string_view::npos) {
                end = value.size();
            }
            auto member = trim(value.substr(start, end - start));
            start = end + 1;
            if (member.empty()) {
                continue;
            }
            if (!out.empty()) {
                out += ' ';
            }
            out += std::string(word) + " " + quote(std::string(member));
        }
        return "write " + (out.empty() ? std::string(word) + " \"…\"" : out);
    };
    const bool member = key == "uml.attributes" || key == "uml.methods";
    const bool attached = key == "bpmn.attachedTo" || key == "bpmn.attachedToRef"
        || key == "bpmn.attr.attachedToRef";
    const bool multiplicity = key == "uml.sourceMultiplicity" || key == "uml.targetMultiplicity";
    if (!member && !attached && !multiplicity) {
        return std::nullopt;
    }
    if (on_line && !multiplicity) {
        return std::string("a line has no ") + (member ? "members" : "element it is attached to")
            + ": remove it";
    }
    if (!on_line && multiplicity) {
        return std::string("a multiplicity belongs on a line, at its ends: remove it");
    }
    if (key == "uml.attributes") {
        return members("attribute");
    }
    if (key == "uml.methods") {
        return members("method");
    }
    if (multiplicity) {
        // Each end says its own: the other key's value is shown too.
        auto source = key == "uml.sourceMultiplicity" ? std::optional(std::string(value))
                                                      : prop_value(decl, "uml.sourceMultiplicity");
        auto target = key == "uml.targetMultiplicity" ? std::optional(std::string(value))
                                                      : prop_value(decl, "uml.targetMultiplicity");
        return "write " + ends_spelling(source, target);
    }
    if (is_dotted_name(value)) {
        return "write on " + std::string(value);
    }
    return std::string("write `on` and the name of the element this one is attached to");
}

bool Lowering::compartment_word(std::string_view word)
{
    if (is_clause_keyword(word)) {
        return true;
    }
    if (!compartment_words_) {
        compartment_words_.emplace();
        for (const auto& k : model().kinds) {
            for (const auto& c : k.compartments) {
                compartment_words_->insert(c.name);
            }
        }
        if (const auto& uses = result_.model.libraries) {
            for (const auto& use : *uses) {
                if (const Json* manifest = known_manifest(use.alias)) {
                    if (const Json* kinds = manifest->get("kinds"); kinds && kinds->is_object()) {
                        for (const auto& [_, k] : kinds->as_object()) {
                            if (const Json* list = k.is_object() ? k.get("compartments") : nullptr;
                                list && list->is_array()) {
                                for (const Json& entry : list->as_array()) {
                                    if (const std::string* name
                                        = library::compartment_entry_name(entry)) {
                                        compartment_words_->insert(*name);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return compartment_words_->contains(word);
}

bool Lowering::unknown_library(std::span<const std::string> lineage) const
{
    for (const auto& kind : lineage) {
        if (auto dot = kind.find(':'); dot != std::string::npos) {
            const std::string_view alias = std::string_view(kind).substr(0, dot);
            const auto& uses = result_.model.libraries;
            const bool used = (options_.libraries && options_.libraries(alias))
                || (uses && std::ranges::any_of(*uses, [&](const LibraryUse& u) {
                       return u.alias == alias;
                   }));
            return used && !known_manifest(alias);
        }
    }
    return false;
}

const Lowering::KnownFacts& Lowering::element_known(const std::string& kind)
{
    auto it = element_facts_.find(kind);
    if (it == element_facts_.end()) {
        const KindBaseResolver bases = fact_kind_bases();
        KnownFacts k { library::element_fact_specs(
                           model().kinds, kind, fact_library_lookup(), bases),
            unknown_library(kind_lineage(model().kinds, kind, bases)) };
        it = element_facts_.emplace(kind, std::move(k)).first;
    }
    return it->second;
}

const Lowering::KnownFacts& Lowering::line_known(const Relationship& r)
{
    if (r.kind) {
        auto it = line_kind_facts_.find(*r.kind);
        if (it == line_kind_facts_.end()) {
            KnownFacts k { library::relationship_fact_specs(
                               model(), r, fact_library_lookup(), fact_kind_bases()),
                unknown_library(
                    std::vector<std::string> { relationship_kind_root(model().kinds, *r.kind) }) };
            it = line_kind_facts_.emplace(*r.kind, std::move(k)).first;
        }
        return it->second;
    }
    const Element* of = model().elements.find(r.source.element);
    const std::string_view source_kind
        = of ? std::string_view(of->written_kind()) : std::string_view();
    auto it = source_kind_facts_.find(source_kind);
    if (it == source_kind_facts_.end()) {
        KnownFacts k;
        if (of) {
            const auto lineage = kind_lineage(model().kinds, source_kind, fact_kind_bases());
            k = { library::plain_line_fact_specs(lineage, fact_library_lookup()),
                unknown_library(lineage) };
        }
        it = source_kind_facts_.emplace(source_kind, std::move(k)).first;
    }
    return it->second;
}

KindBaseResolver Lowering::fact_kind_bases() const
{
    return first_of(options_.kind_bases, library::builtin_kind_bases(result_.model.libraries));
}

void Lowering::fact_clause(const Node& c, Facts& facts)
{
    const Node* name = c.child(NodeType::Name);
    const Node* value = c.last_child();
    if (!name || !value || value == name) {
        return;
    }
    const bool quoted = value->type == NodeType::String;
    std::string v = quoted ? unquote(text(*value)) : std::string(text(*value));
    std::string n(text(*name));
    if (Fact* f = find_fact(facts, n)) {
        f->values.push_back(std::move(v));
        return;
    }
    facts.push_back(
        { std::move(n), { std::move(v) }, quoted ? FactValueKind::Text : FactValueKind::Word });
}

void Lowering::keep_written_quoting(const library::FactProblem& problem)
{
    auto flip = [&](const Facts& facts) -> std::optional<Facts> {
        if (problem.fact >= facts.size()
            || !misquoted_.contains({ problem.relationship, problem.owner, facts[problem.fact].name,
                *problem.counted })) {
            return std::nullopt;
        }
        Facts flipped = facts;
        FactValueKind& kind = flipped[problem.fact].value_kind;
        kind = kind == FactValueKind::Text ? FactValueKind::Word : FactValueKind::Text;
        return flipped;
    };
    if (problem.relationship) {
        const Relationship* r = model().relationships.find(problem.owner);
        if (auto facts = r ? flip(r->facts) : std::nullopt) {
            Relationship updated = *r;
            updated.facts = std::move(*facts);
            model().relationships.set(problem.owner, std::move(updated));
        }
    } else {
        const Element* e = model().elements.find(problem.owner);
        if (auto facts = e ? flip(e->facts) : std::nullopt) {
            Element updated = *e;
            updated.facts = std::move(*facts);
            model().elements.set(problem.owner, std::move(updated));
        }
    }
}

bool Lowering::misquoted_values(
    const PendingFacts& p, std::span<const FactSpec> specs, std::optional<Facts>& facts)
{
    std::map<std::string_view, std::vector<const Node*>, std::less<>>
        clauses; // the valued clauses of each name
    for (const auto& c : p.node->children) {
        if (c.type != NodeType::Fact) {
            continue;
        }
        const Node* name = c.child(NodeType::Name);
        if (name && c.last_child() != name) {
            clauses[text(*name)].push_back(&c);
        }
    }
    bool changed = false;
    for (const auto& [n, written] : clauses) {
        const FactSpec* spec = find_fact_spec(specs, n);
        if (!spec || written.size() < 2 || spec->type == FactType::Elements) {
            continue;
        }
        auto quoted = [](const Node* c) { return c->last_child()->type == NodeType::String; };
        if (std::ranges::all_of(
                written, [&](const Node* c) { return quoted(c) == quoted(written.front()); })) {
            continue;
        }
        const bool text_fact = spec->type == FactType::Text;
        for (std::size_t i = 0; i < written.size(); ++i) {
            if (quoted(written[i]) == text_fact) {
                continue;
            }
            report(Severity::Warning, span(*written[i]),
                misquoted_message(*spec, unquote(text(*written[i]->last_child()))));
            misquoted_.insert({ p.relationship, p.id, std::string(n), i });
        }
        if (!facts) {
            const Element* e = p.relationship ? nullptr : model().elements.find(p.id);
            const Relationship* r = p.relationship ? model().relationships.find(p.id) : nullptr;
            facts = r ? r->facts : e->facts;
        }
        if (Fact* f = find_fact(*facts, n)) {
            f->value_kind = text_fact ? FactValueKind::Text : FactValueKind::Word;
            changed = true;
        }
    }
    return changed;
}

std::string Lowering::misquoted_message(const FactSpec& spec, const std::string& value)
{
    const std::string name = "\"" + spec.name + "\"";
    switch (spec.type) {
    case FactType::Text:
        return name + " is a text in quotes: " + spec.name + " \"" + value + "\"";
    case FactType::Element:
    case FactType::Elements:
        return name + " names an element, not a text: " + spec.name + " " + value;
    case FactType::Values:
    case FactType::Bool:
        break;
    }
    const auto words = library::fact_words(spec);
    if (std::ranges::find(words, value) != words.end()) {
        return name + " is a word, not a text: " + spec.name + " " + value;
    }
    return name + " is " + library::quote_list(words) + ", not \"" + value + "\"";
}

const Json* Lowering::known_manifest(std::string_view alias) const
{
    if (options_.libraries) {
        if (const Json* given = options_.libraries(alias)) {
            return given;
        }
    }
    if (!result_.model.libraries) {
        return nullptr;
    }
    for (const auto& use : *result_.model.libraries) {
        if (use.alias == alias) {
            return library::builtin_bundle(use.name);
        }
    }
    return nullptr;
}

void Lowering::resolve_facts()
{
    if (pending_facts_.empty()) {
        return;
    }
    const library::LibraryLookup lookup = fact_library_lookup();
    const KindBaseResolver bases = fact_kind_bases();
    for (const auto& p : pending_facts_) {
        const Element* e = p.relationship ? nullptr : model().elements.find(p.id);
        const Relationship* r = p.relationship ? model().relationships.find(p.id) : nullptr;
        if (!e && !r) {
            continue;
        }
        const KnownFacts* known = e ? &element_known(e->written_kind()) : &line_known(*r);
        const auto& [specs, unknown] = *known;
        if (!p.has_fact_clause && specs.empty()) {
            continue; // only `prop` clauses, and no fact to mistake them for
        }
        std::optional<Facts> facts; // a copy once a value resolves
        bool changed = false;
        if (misquoted_values(p, specs, facts)) {
            changed = true;
        }
        std::map<std::string, std::size_t, std::less<>> seen; // clauses of each name so far
        for (const auto& c : p.node->children) {
            if (c.type == NodeType::Prop) {
                prop_as_fact(c, specs);
                continue;
            }
            if (c.type != NodeType::Fact) {
                continue;
            }
            const Node* name = c.child(NodeType::Name);
            if (!name) {
                continue;
            }
            const Node* value = c.last_child();
            const std::string_view n = text(*name);
            const FactSpec* spec = find_fact_spec(specs, n);
            if (value == name) { // `loop` with its value missing
                if (library::is_style_key(n)) {
                    report(Severity::Error, span(c), *not_a_fact(n, "value", p));
                } else if (!spec && !unknown) { // a kind whose facts are known has no such fact
                    report(Severity::Error, span(c), no_clause_message(n, p));
                } else {
                    report(Severity::Error, span(c), missing_value_message(n, spec));
                }
                continue;
            }
            const std::size_t index = seen[std::string(n)]++;
            // A look is never a fact (style keys are reserved); a misspelt clause only where the
            // kind's facts are known.
            if (library::is_style_key(n) || (!spec && !unknown)) {
                if (auto message = not_a_fact(n, text(*value), p)) {
                    report(Severity::Error, span(c), *message);
                    not_facts_.insert({ p.relationship, p.id + '\n' + std::string(n) });
                    continue;
                }
            }
            if (!spec || (spec->type != FactType::Element && spec->type != FactType::Elements)) {
                continue;
            }
            if (value->type != NodeType::QualifiedName) {
                continue; // a text: fact_problems reports it
            }
            if (!facts) {
                facts = r ? r->facts : e->facts;
            }
            Fact* f = find_fact(*facts, n);
            if (!f || f->value_kind == FactValueKind::Text || index >= f->values.size()) {
                continue;
            }
            auto path = qualified(value);
            auto found = path && !library_spelled(*value) ? resolve(*path, p.scope) : std::nullopt;
            if (!found) {
                continue; // stays a word, which fact_problems reports
            }
            referenced(*value, *found);
            f->values[index] = found->element;
            f->value_kind = FactValueKind::Element;
            changed = true;
        }
        if (!changed) {
            continue;
        }
        if (r) {
            Relationship updated = *r;
            updated.facts = std::move(*facts);
            model().relationships.set(p.id, std::move(updated));
        } else {
            Element updated = *e;
            updated.facts = std::move(*facts);
            model().elements.set(p.id, std::move(updated));
        }
    }
    library::MisquotedValue misquoted;
    if (!misquoted_.empty()) {
        misquoted = [this](std::string_view owner, bool relationship, std::string_view fact,
                        std::size_t value) {
            return misquoted_.contains(
                { relationship, std::string(owner), std::string(fact), value });
        };
    }
    const auto problems = library::fact_problems(model(), lookup, bases, { }, misquoted);
    for (const auto& problem : problems) {
        const Element* e = problem.relationship ? nullptr : model().elements.find(problem.owner);
        const Relationship* r
            = problem.relationship ? model().relationships.find(problem.owner) : nullptr;
        const Facts* facts = e ? &e->facts : r ? &r->facts : nullptr;
        if (facts && problem.fact < facts->size()
            && not_facts_.contains(
                { problem.relationship, problem.owner + '\n' + (*facts)[problem.fact].name })) {
            continue; // reported as what it more likely is
        }
        if (auto at = fact_clause_span(
                result_, problem.owner, problem.relationship, problem.fact, problem.value)) {
            auto [severity, message]
                = fact_problem_message(src_, result_, *at, problem, &kinds_in_use());
            // An unknown text fact on a kind with compartments may be a compartment's line
            // misspelt.
            if (e && !problem.value && problem.fact < e->facts.size()
                && e->facts[problem.fact].value_kind == FactValueKind::Text) {
                if (const KindCompartments& k = kind_compartments_of(e->kind);
                    k.names && !k.names->empty()) {
                    const std::string& name = e->facts[problem.fact].name;
                    message += "; its compartments are ";
                    for (std::size_t i = 0; i < k.names->size(); ++i) {
                        message += (i == 0 ? ""
                                           : i + 1 == k.names->size() ? " or "
                                                                      : ", ")
                            + (*k.names)[i];
                    }
                    // As the facts' hint, when there is more than the one compartment just named to
                    // pick.
                    if (k.names->size() > 1) {
                        if (auto near = closest(name, *k.names)) {
                            message += "; did you mean " + *near + "?";
                        }
                    }
                }
            }
            report(severity, *at, std::move(message));
        }
    }
    // Reported where each value is written: now each fact keeps the value that counts.
    library::keep_counted_values(model(), problems);
    // With no value the kind takes, the last one counts as it was written: a misquoted one keeps
    // its quoting, as it would alone.
    if (!misquoted_.empty()) {
        for (const auto& problem : problems) {
            if (problem.counted && problem.value == 1) {
                keep_written_quoting(problem); // once a fact
            }
        }
    }
}

std::optional<std::string> Lowering::not_a_fact(
    std::string_view name, std::string_view value, const PendingFacts& p) const
{
    if (library::is_style_key(name)) {
        return library::look_message(
            p.id, p.relationship, std::string(name) + " " + std::string(value));
    }
    if (auto clause = clause_meant(name, !value.empty() && value.front() == '"')) {
        return "Unknown clause \"" + std::string(name) + "\"; did you mean " + *clause + "?";
    }
    return std::nullopt;
}

std::string Lowering::no_clause_message(std::string_view name, const PendingFacts& p) const
{
    const std::string n(name);
    std::string out
        = "\"" + n + "\" is no clause of this " + (p.relationship ? "line" : "declaration") + ": ";
    if (!p.node->child(NodeType::Label)) {
        out += "a label is a text in quotes (\"" + n + "\"), and ";
    }
    return out + "a clause has a value on its line";
}

std::string Lowering::missing_value_message(std::string_view name, const FactSpec* spec)
{
    const std::string n(name);
    if (!spec) {
        return "\"" + n + "\" needs a value on its line: " + n + " value";
    }
    switch (spec->type) {
    case FactType::Text:
        return "\"" + n + "\" needs a text in quotes: " + n + " \"…\"";
    case FactType::Element:
    case FactType::Elements:
        return "\"" + n + "\" needs an element: " + n + " name";
    case FactType::Values:
    case FactType::Bool:
        break;
    }
    std::string words;
    const auto list = library::fact_words(*spec);
    for (std::size_t i = 0; i < list.size(); ++i) {
        words += (i == 0 ? "" : i + 1 == list.size() ? " or " : ", ") + list[i];
    }
    return "\"" + n + "\" needs a value: " + words;
}

void Lowering::prop_as_fact(const Node& c, std::span<const FactSpec> specs)
{
    if (specs.empty()) {
        return; // no fact to be mistaken for
    }
    auto strings = c.all(NodeType::String);
    if (strings.size() < 2) {
        return;
    }
    const std::string key = unquote(text(*strings[0]));
    const FactSpec* spec = find_fact_spec(specs, key);
    if (!spec) {
        return;
    }
    const std::string value = unquote(text(*strings[1]));
    const bool word = spec->type != FactType::Text && is_word_name(value);
    report(Severity::Warning, span(c),
        "\"" + key + "\" is a fact of its kind: write it as a clause, " + key + " "
            + (word ? value : quote(value)));
}

std::optional<NodeType> Lowering::fact_or_prop(const Node& decl)
{
    std::optional<NodeType> out;
    for (const auto& c : decl.children) {
        if (c.type == NodeType::Fact) {
            return c.type;
        }
        if (c.type == NodeType::Prop) {
            out = c.type;
        }
    }
    return out;
}

bool Lowering::known_libraries_declare_facts() const
{
    if (!result_.model.libraries) {
        return false;
    }
    auto declares = [](const Json* entries) {
        if (!entries || !entries->is_object()) {
            return false;
        }
        return std::ranges::any_of(entries->as_object(), [](const auto& entry) {
            return entry.second.is_object() && entry.second.get("facts") != nullptr;
        });
    };
    auto manifest_declares = [&](const Json& m) {
        if (!m.is_object()) {
            return false;
        }
        const Json* plain = m.get("plainRelationship");
        return declares(m.get("kinds")) || declares(m.get("shapes"))
            || declares(m.get("relationships"))
            || (plain && plain->is_object() && plain->get("facts"));
    };
    return std::ranges::any_of(*result_.model.libraries, [&](const LibraryUse& use) {
        const Json* m = known_manifest(use.alias);
        if (!m) {
            return false;
        }
        // A built-in bundle never changes: its answer is worked out once per process.
        if (m == library::builtin_bundle(use.name)) {
            static std::mutex mutex;
            static std::map<const Json*, bool> builtin;
            const std::scoped_lock lock(mutex);
            auto it = builtin.find(m);
            if (it == builtin.end()) {
                it = builtin.emplace(m, manifest_declares(*m)).first;
            }
            return it->second;
        }
        return manifest_declares(*m);
    });
}

} // namespace dd::dsl::lowering
