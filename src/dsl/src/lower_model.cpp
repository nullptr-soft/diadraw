// The lowering of a text (lowering.hpp), phase by phase. The model: the `model` block's elements,
// relationships, groups and scenarios, and the named lines lowered once every name is known.

#include "lowering.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"

namespace dd::dsl::lowering {

namespace {

    /// The family of outlines a shape means in a notation: a decision is a rhombus whatever its
    /// size, a start a rounded end. Empty for outlines that are decoration.
    std::string_view outline_family_of_shape(std::string_view base)
    {
        if (base == "person" || base == "actor") {
            return "person";
        }
        if (base == "rhombus") {
            return "decision";
        }
        if (base == "stadium" || base == "circle" || base == "ellipse") {
            return "terminal";
        }
        return { };
    }

    /// The scope one level further in.
    std::vector<std::string> with(std::vector<std::string> scope, const std::string& more)
    {
        scope.push_back(more);
        return scope;
    }

} // namespace

void Lowering::model_head(const Node& block)
{
    ModelSource src { span(block), { }, std::nullopt, clauses(block), std::nullopt };
    if (const Node* keyword = block.first_child()) {
        src.keyword = span(*keyword);
    }
    if (const Node* body = block.child(NodeType::ModelBody)) {
        src.body = span(*body);
    }
    bool gives = false;
    if (const Node* label = block.child(NodeType::Label)) {
        if (const Node* value = label->child(NodeType::String)) {
            if (model().title) {
                report(Severity::Warning, span(*label),
                    "The model's title is already set; the last one wins");
            }
            model().title = unquote(text(*value));
            src.label = span(*label);
            gives = true;
        }
    }
    for (const auto& c : block.children) {
        const Node* value = c.last_child();
        // A description still being typed (its value an error) gives nothing.
        if (c.type != NodeType::Description || !value || value == c.first_child()
            || value->type == NodeType::Error) {
            continue;
        }
        if (model().description) {
            report(Severity::Warning, span(c),
                "The model's description is already set; the last one wins");
        }
        model().description = unquote(text(*value));
        gives = true;
    }
    auto& map = result_.source_map;
    if (gives) {
        ++map.model_heads;
    }
    if (gives || !map.model_head) {
        map.model_head = std::move(src);
    }
}

void Lowering::model_body(const Node& top)
{
    // The bodies around the statement being read, innermost last: kept here, not in calls that
    // nest as deep as the text does.
    struct Level {
        const Node* body;
        std::size_t next; ///< the index of the statement to read next
        std::vector<std::string> scope;
        std::optional<GroupId> group;
    };
    std::vector<Level> levels;
    levels.push_back({ &top, 0, { }, std::nullopt });
    while (!levels.empty()) {
        Level& level = levels.back();
        if (level.next == level.body->children.size()) {
            levels.pop_back();
            continue;
        }
        const Node& child = level.body->children[level.next++];
        switch (child.type) {
        case NodeType::ElementDecl:
            if (const Node* body = element(child, level.scope, level.group)) {
                // Groups do not cross element boundaries: children start outside any group.
                Level inner { body, 0,
                    with(level.scope, std::string(text(*child.child(NodeType::Name)))),
                    std::nullopt };
                levels.push_back(std::move(inner));
            }
            break;
        case NodeType::Relationship:
            pending_.push_back({ &child, level.scope });
            break;
        case NodeType::Scenario:
            pending_scenario(child, level.scope);
            break;
        case NodeType::Group:
            if (auto id = group_decl(child, level.scope, level.group)) {
                Level inner { child.child(NodeType::ModelBody), 0, level.scope, std::move(id) };
                levels.push_back(std::move(inner));
            }
            break;
        case NodeType::Port:
            removed_port_clause(child, level.scope);
            break;
        default:
            break;
        }
    }
}

/// Puts a scenario off until every element is known, and notes its id so that others can refer to
/// it.
void Lowering::pending_scenario(const Node& node, const std::vector<std::string>& scope)
{
    scenarios_.push_back({ &node, scope });
    if (const Node* name_node = node.child(NodeType::Name)) {
        scenario_ids_.insert(join(with(scope, std::string(text(*name_node))), "."));
    }
}

namespace {

    /// Takes out of `written` what drop_orphan_constraints takes out of `steps`, one for each.
    void drop_orphan_sources(std::vector<StepSource>& written,
        const std::vector<SequenceItem>& steps, const std::set<std::string, std::less<>>& names)
    {
        std::vector<StepSource> stay;
        stay.reserve(written.size());
        for (std::size_t i = 0; i < steps.size(); ++i) {
            if (is_orphan_constraint(steps[i], names)) {
                continue;
            }
            StepSource& source = stay.emplace_back(std::move(written[i]));
            if (const auto* frame = std::get_if<SequenceFrame>(&steps[i])) {
                for (std::size_t s = 0; s < frame->sections.size(); ++s) {
                    drop_orphan_sources(source.sections[s], frame->sections[s].items, names);
                }
            } else if (const auto* coregion = std::get_if<SequenceCoregion>(&steps[i])) {
                drop_orphan_sources(source.sections[0], coregion->items, names);
            }
        }
        written = std::move(stay);
    }

} // namespace

void Lowering::scenario(const Node& node, const std::vector<std::string>& scope)
{
    const Node* name_node = node.child(NodeType::Name);
    if (!name_node) {
        return;
    }
    std::string local(text(*name_node));
    Scenario s;
    s.id = join(with(scope, local), ".");
    const Node* label_node = node.child(NodeType::Label);
    s.name = label_node ? unquote(text(*label_node)) : local;
    const Node* body = node.child(NodeType::SeqBody);
    step_names_.clear();
    refused_names_.clear();
    step_refs_.clear();
    seen_.clear();
    destroyed_.clear();
    std::vector<StepSource> written;
    if (body) {
        s.steps = sequence_items(*body, scope, written);
    }
    // Constraints and orderings may name a message written after them.
    bool orphans = false;
    for (const auto& [name, at] : step_refs_) {
        if (step_names_.contains(name)) {
            continue;
        }
        orphans = true;
        if (!refused_names_.contains(name)) {
            report(Severity::Error, at,
                "No message is named \"" + name + "\" in this scenario; name one as " + name
                    + " = a -> b \"…\"");
        }
    }
    // Those are left out, so the scenario's other steps still come in.
    if (orphans) {
        drop_orphan_sources(written, s.steps, step_names_);
        drop_orphan_constraints(s.steps, step_names_);
    }
    std::string id = s.id;
    if (auto had = imported_name(id)) {
        report(Severity::Error, span(*name_node), declared_in_import("Scenario", id, *had));
        return;
    }
    if (!apply(op::AddScenario { std::move(s) }, span(*name_node))) {
        return;
    }
    ScenarioSource src;
    src.decl = span(node);
    src.name = span(*name_node);
    src.steps = std::move(written);
    src.keyword = span(*node.child(NodeType::Keyword)); // the parser makes no scenario without it
    if (label_node) {
        src.label = span(*label_node);
    }
    if (body) {
        src.body = span(*body);
    }
    result_.source_map.scenarios[id] = std::move(src);
}

std::vector<ClauseSource> Lowering::clauses(const Node& node)
{
    std::vector<ClauseSource> out;
    for (const auto& c : node.children) {
        const Node* value = c.last_child();
        if (!value || value == c.first_child()) {
            continue;
        }
        using K = ClauseSource::Kind;
        switch (c.type) {
        case NodeType::Classifier:
            out.push_back({ K::Classifier, span(c), unquote(text(*value)) });
            break;
        case NodeType::Shape:
            out.push_back({ K::Shape, span(c), { } });
            break;
        case NodeType::Description:
            out.push_back({ K::Description, span(c), { } });
            break;
        case NodeType::StyleProp:
            out.push_back({ K::Style, span(c), { } });
            break;
        case NodeType::Tag:
            out.push_back({ K::Tag, span(c), unquote(text(*value)) });
            break;
        case NodeType::Member:
            out.push_back(
                { K::Member, span(c), unquote(text(*value)), std::string(text(*c.first_child())) });
            break;
        case NodeType::On:
            out.push_back({ K::On, span(c), { } });
            break;
        case NodeType::Fact:
            if (const Node* name = c.child(NodeType::Name)) {
                out.push_back({ K::Fact, span(c), std::string(text(*name)) });
            }
            break;
        case NodeType::In:
            out.push_back({ K::In, span(c), { } });
            break;
        case NodeType::Multiplicity:
            // The key says how many values it has: only one with both is rewritten by the patcher.
            out.push_back(
                { K::Multiplicity, span(c), std::to_string(c.all(NodeType::String).size()) });
            break;
        case NodeType::End:
            // A stray fact (`a -> b composite`) has no end to stand for.
            if (c.first_child() && c.first_child()->type == NodeType::Keyword) {
                out.push_back({ text(*c.first_child()) == "source" ? K::SourceEnd : K::TargetEnd,
                    span(c), { } });
            }
            break;
        case NodeType::Prop: {
            auto strings = c.all(NodeType::String);
            if (strings.size() >= 2) {
                out.push_back({ K::Prop, span(c), unquote(text(*strings[0])) });
            }
            break;
        }
        default:
            break;
        }
    }
    return out;
}

const Node* Lowering::element(
    const Node& node, const std::vector<std::string>& scope, const std::optional<GroupId>& group)
{
    const Node* name_node = node.child(NodeType::Name);
    const Node* kind_node = node.child(NodeType::ElementKind);
    if (!name_node || !kind_node) {
        return nullptr;
    }
    std::string local(text(*name_node));
    std::string id = join(with(scope, local), ".");
    std::string kind = kind_text(*kind_node);
    if (auto dot = kind.find(':'); dot != std::string::npos) {
        // A library's kind: a built-in library's is checked here, one on disk by the host, once it
        // is resolved.
        std::string alias = kind.substr(0, dot);
        if (!used_alias(alias)) {
            report(Severity::Warning, span(*kind_node), unimported_alias(alias));
        } else {
            check_library_kind(kind, span(*kind_node), id, /*declaration=*/false);
        }
    } else if (is_relationship_kind(model().kinds, kind)) {
        // Worded as a library's relationship kind on an element is.
        report(Severity::Warning, span(*kind_node),
            library::KindMiss { library::KindMiss::Why::Relationship, { } }.message(kind, id, { }));
    } else if (kind == kNoteBase) {
        // A note explains a picture: it is a view's, beside what it is about.
        const Node* words = node.child(NodeType::Label);
        retired_notes_.push_back({ span(*kind_node), id,
            words ? std::optional<std::string>(text(*words)) : std::nullopt });
    } else if (!is_builtin_kind(kind) && !find_kind(model().kinds, kind)) {
        unknown_kinds_.emplace_back(span(*kind_node), kind);
    }
    members_as_facts(node, &kind, [&]() -> const KnownFacts& { return element_known(kind); });
    const Node* label_node = node.child(NodeType::Label);
    const Node* body = node.child(NodeType::ModelBody);

    Element e;
    e.id = id;
    e.kind = kind;
    e.name = label_node ? unquote(text(*label_node)) : local;
    if (!scope.empty()) {
        e.parent = join(scope, ".");
    }
    e.group = group;
    NodeTypeSet seen;
    // Filled on its first compartment line.
    const std::optional<std::vector<std::string>>* compartment_names = nullptr;
    const Node* first_look = nullptr; // the first `shape` or `style "…"` clause
    const Node* style_node = nullptr;
    std::vector<const Node*> on_clauses; // `on ship`, resolved once every element is declared
    std::vector<const Node*> in_clauses; // `in finance europe`, the same
    for (const auto& c : node.children) {
        const Node* value = c.last_child();
        if (c.type == NodeType::On && value == c.first_child()) {
            report(Severity::Error, span(c),
                "`on` names the element this one is attached to, on the same line: on ship");
            continue;
        }
        if (c.type == NodeType::In && value == c.first_child()) {
            report(Severity::Error, span(c),
                "`in` names the groups this one belongs to, on the same line: in finance");
            continue;
        }
        if (!value
            || (value == c.first_child() && c.type != NodeType::End
                && c.type != NodeType::Multiplicity)) {
            continue;
        }
        switch (c.type) {
        case NodeType::Classifier:
            e.classifiers.push_back(unquote(text(*value)));
            check_element_classifier(e.kind, e.classifiers.back(), span(c));
            break;
        case NodeType::Prop:
            prop(c, e.properties, node, false);
            break;
        case NodeType::Description:
            check_repeated(c, seen);
            e.description = unquote(text(*value));
            break;
        case NodeType::Shape:
            check_repeated(c, seen);
            e.shape = written(*value);
            if (!first_look) {
                first_look = &c;
            }
            break;
        case NodeType::Tag:
            e.tags.push_back(unquote(text(*value)));
            break;
        case NodeType::StyleProp:
            check_repeated(c, seen);
            style_node = value;
            if (!first_look) {
                first_look = &c;
            }
            break;
        case NodeType::Member: {
            const std::string word(text(*c.first_child()));
            // The kind's compartments, looked up once for all of the element's lines.
            if (!compartment_names) {
                compartment_names = &kind_compartments_of(kind).names;
            }
            if (auto problem = compartment_problem(kind, word, *compartment_names)) {
                report(Severity::Error, span(*c.first_child()), *problem);
                break;
            }
            e.add_compartment_line(word, unquote(text(*value)));
            break;
        }
        // Every `on` and `in` is checked once the elements are declared; the last valid one counts.
        case NodeType::On:
            on_clauses.push_back(&c);
            break; // resolve_on reports a repeat
        case NodeType::In:
            in_clauses.push_back(&c);
            break; // and resolve_in

        case NodeType::Multiplicity:
            report(Severity::Error, span(c),
                "A multiplicity is written on a line, at its ends: a -> b source multiplicity "
                "\"1\" target "
                "multiplicity \"*\"");
            break;
        case NodeType::End:
            report_after_in(node, c, Severity::Error,
                "\"" + std::string(text(*c.first_child()))
                    + "\" says what a line says about its end; an element has none");
            break;
        case NodeType::Fact:
            fact_clause(c, e.facts);
            break;
        default:
            break;
        }
    }
    if (!on_clauses.empty()) {
        pending_on_.push_back({ id, std::move(on_clauses), scope });
    }
    if (auto facts = fact_or_prop(node);
        facts && (*facts == NodeType::Fact || props_may_be_facts_)) {
        pending_facts_.push_back({ id, false, *facts == NodeType::Fact, &node, scope });
    }
    if (!in_clauses.empty()) {
        pending_in_.push_back({ id, std::move(in_clauses), scope });
    }
    if (first_look) { // a look is a style rule
        if (!old_drawio_import(*first_look, e.properties)) {
            looks_on_declaration(*first_look, id, e.shape, style_node);
        }
        e.shape.reset();
    }

    // A port sits on the edge of the element it is declared in, and holds nothing.
    const bool port = is_port(e.kind);
    if (port && scope.empty()) {
        // The model has no place for it, so it is left out (and the lines to it report that).
        report(Severity::Error, span(*kind_node),
            (kind == kPortKind ? "A port sits" : "\"" + kind + "\" is a kind of port, which sits")
                + " on an element's edge: declare it in that element's body, as `api = component { "
                + local + " = " + kind + " }`");
        return nullptr;
    }
    bool holds_nothing = false; // its braces are kept in the source map, and not read
    if (port && body
        && std::any_of(body->children.begin(), body->children.end(), [](const Node& c) {
               return c.type == NodeType::ElementDecl || c.type == NodeType::Relationship
                   || c.type == NodeType::Scenario || c.type == NodeType::Group
                   || c.type == NodeType::Port;
           })) {
        report(Severity::Error, span(*body),
            "A port holds nothing: declare what is in its braces beside it");
        holds_nothing = true;
    }

    // Its parent's kind may say that its elements hold no others; a port is on the parent's edge.
    if (e.parent && !port) {
        if (const Element* owner = model().elements.find(*e.parent);
            owner && !can_contain(owner->kind)) {
            // Left out with what is in its own braces, as a port with no owner is.
            report(Severity::Error, span(*name_node),
                "\"" + owner->id + "\" (" + owner->kind
                    + ") can't contain other elements: declare `" + local
                    + "` beside it, not inside it");
            left_out_.try_emplace(id, line_of(name_node->from));
            return nullptr;
        }
    }

    if (auto had = imported_name(e.id)) {
        report(Severity::Error, span(*name_node), declared_in_import("Element", e.id, *had));
        return nullptr;
    }
    if (!apply(op::AddElement { std::move(e) }, span(*name_node))) {
        return nullptr;
    }
    ElementSource src { span(node), span(*name_node), span(*kind_node), std::nullopt, std::nullopt,
        { } };
    if (label_node) {
        src.label = span(*label_node);
    }
    if (body) {
        src.body = span(*body);
    }
    src.clauses = clauses(node);
    if (compartment_names) {
        with_members_.emplace_back(id, &node);
    }
    result_.source_map.elements[id] = std::move(src);
    return holds_nothing ? nullptr : body;
}

void Lowering::check_kind_classifier(
    const std::string& written, const std::string& classifier, Span at, bool line)
{
    // A kind declared on a uml kind (`kind phone = uml:node { }`) draws as its root does.
    const std::string kind = relationship_kind_root(result_.model.kinds, written);
    const auto dot = kind.find(':');
    if (dot == std::string::npos || !result_.model.libraries) {
        return;
    }
    const std::string_view alias = std::string_view(kind).substr(0, dot);
    const auto& uses = *result_.model.libraries;
    // Only a library the document uses: an unknown kind has a warning of its own.
    if (std::none_of(uses.begin(), uses.end(),
            [&](const LibraryUse& u) { return u.alias == alias && u.name == "uml"; })) {
        return;
    }
    const std::string_view own_kind = std::string_view(kind).substr(dot + 1);
    const auto said = library::uml_keyword_kind(classifier, line);
    if (!said) {
        return;
    }
    if (*said == own_kind) {
        report(Severity::Warning, at,
            "classifier \"" + classifier + "\" is the keyword " + written
                + " draws already: leave the classifier out");
        return;
    }
    std::string better = std::string(alias) + ':' + std::string(*said);
    if (written != kind) {
        // A declared kind keeps its look: a kind built on the other one, not the declared kind
        // dropped. The one to rebase is the kind in the chain that sits on the uml kind.
        std::string on_root = written;
        for (std::size_t n = 0; n <= result_.model.kinds.size(); ++n) {
            const KindDef* def = find_kind(result_.model.kinds, on_root);
            if (!def || !def->base || *def->base == kind) {
                break;
            }
            on_root = *def->base;
        }
        report(Severity::Warning, at,
            "classifier \"" + classifier + "\" is what " + better + " says: build a kind on "
                + better + " (kind " + on_root + " = " + better
                + " { … }, or a new one) and leave the classifier out");
        return;
    }
    if (line) {
        better = "-[" + better + "]->";
    }
    report(Severity::Warning, at,
        "classifier \"" + classifier + "\" is what " + better + " says: write " + better
            + " and leave the classifier out");
}

const std::string& Lowering::unknown_kind(const std::string& kind)
{
    auto it = unknown_kind_messages_.find(kind);
    if (it == unknown_kind_messages_.end()) {
        it = unknown_kind_messages_.emplace(kind, unknown_kind_message(kind)).first;
    }
    return it->second;
}

/// Reports each element of the old kind `note`, with the line to write in a view instead.
void Lowering::report_retired_notes()
{
    for (const auto& note : retired_notes_) {
        // The view's line keeps the note's words and the element it was on; a line cannot anchor
        // a view's note, and with nothing to be beside the note stacks on the right.
        const Element* e = result_.model.elements.find(note.id);
        std::string line = "note " + note.words.value_or("\"…\"");
        if (e && e->on && result_.model.elements.contains(*e->on)) {
            line += " right of " + *e->on;
        }
        report(Severity::Error, note.at,
            "An element has no kind note: a note belongs to a view. Write it in a view, " + line
                + "; or, for a remark that is part of the model, use a notation's comment "
                  "(uml:comment, bpmn:annotation) or a kind this document builds on note (kind "
                  "remark = note { })");
    }
}

/// Says that a kind is unknown and what to write, by the first of these that fits: a library that
/// has it, a shape of that name, or a known kind spelled almost the same.
std::string Lowering::unknown_kind_message(const std::string& kind) const
{
    std::string message = "Unknown element kind \"" + kind + "\"";
    // UML's, BPMN's and the flowchart's kinds are their libraries': `uml:class`, `bpmn:task`,
    // `fc:tape`.
    // A library the document already uses wins: `data` is both bpmn's and the flowchart's. When it
    // uses more than one that has the kind, each is named.
    std::vector<std::string> libraries;
    for (const char* name : { "uml", "bpmn", "flowchart" }) {
        if (library::builtin_kind_ids(name).count(kind)) {
            libraries.emplace_back(name);
        }
    }
    if (!libraries.empty()) {
        std::string used;
        if (const auto& uses = result_.model.libraries) {
            for (const auto& library : libraries) {
                for (const auto& use : *uses) {
                    if (use.name == library && !use.alias.empty()) {
                        used += (used.empty() ? "" : " or ") + use.alias + ':' + kind;
                    }
                }
            }
        }
        if (!used.empty()) {
            return message + "; write " + used;
        }
        std::string names;
        std::string fixes;
        for (std::size_t i = 0; i < libraries.size(); ++i) {
            std::string_view sep; // "a", "a and b", "a, b, and c"
            if (i + 1 < libraries.size()) {
                sep = i == 0 ? "" : ", ";
            } else if (i > 0) {
                sep = libraries.size() > 2 ? ", and " : " and ";
            }
            names += sep;
            names += libraries[i];
            // The `import` the apps' Add would write: the preferred alias (`fc` for the flowchart
            // library, as the docs write it), or `fc2`, `fc3`… when the document has the name.
            // Asked once the model is lowered, so that every name is known (unknown-kind warnings
            // wait for it).
            const LibraryUse use = library::new_library_use(result_.model, libraries[i]);
            fixes += std::string(i == 0 ? "" : ", or ") + "add " + print_use(use) + " and write "
                + use.alias + ':' + kind;
        }
        return message + ": it is the " + names
            + (libraries.size() == 1 ? " library's; " : " libraries'; ") + fixes;
    }
    if (is_base_shape(kind)) {
        std::string drawn_by;
        if (kind != "rect" && kind != "rounded") {
            for (const auto& k : builtin_kinds()) {
                if (kind_shape(k) == kind) {
                    drawn_by += (drawn_by.empty() ? "" : " or ") + k;
                }
            }
        }
        return message + ": " + kind + " is a shape. "
            + (drawn_by.empty() ? "Give a kind and the shape, as container \"…\" shape " + kind
                                : "Use a kind that draws it (" + drawn_by
                        + "), or any kind with shape " + kind);
    }
    std::vector<std::string> known = builtin_kinds();
    for (const auto& k : result_.model.kinds) {
        known.push_back(k.name);
    }
    if (auto near = closest(kind, known)) {
        return message + "; did you mean " + *near + "?";
    }
    return message;
}

void Lowering::check_shape(const std::string& kind, const std::string& shape, Span at)
{
    if (shape.find(':') != std::string::npos) {
        return; // a library's shape
    }
    std::optional<std::string> outline = kind_shape(kind);
    std::string_view kind_family
        = outline ? outline_family_of_shape(*outline) : std::string_view { };
    if (!outline && (outline = library_kind_outline(kind))) {
        kind_family = outline_family_of_shape(*outline);
        if (kind_family.empty()) {
            kind_family = kind;
        }
    }
    std::string_view shape_family = outline_family_of_shape(base_shape(shape, kind));
    if (kind_family.empty() || shape_family.empty() || kind_family == shape_family) {
        return;
    }
    report(Severity::Warning, at,
        "shape " + shape + " contradicts kind " + kind + ", which draws as "
            + outline.value_or("rect")
            + ": the kind still says what the element is (as in BPMN export)");
}

std::optional<std::string> Lowering::library_kind_outline(std::string_view kind) const
{
    const std::string library = builtin_library_of(kind);
    if (library.empty()) {
        return std::nullopt;
    }
    const Json* bundle = library::builtin_bundle(library);
    const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
    const Json* own
        = kinds && kinds->is_object() ? kinds->get(kind.substr(kind.find(':') + 1)) : nullptr;
    const Json* base = own && own->is_object() ? own->get("base") : nullptr;
    if (!base || !base->is_string()) {
        return std::nullopt;
    }
    return base->as_string();
}

/// Follows the document's own kinds down to the built-in library's one, and looks that up.
std::optional<Lowering::LibraryKind> Lowering::library_kind(std::string_view kind) const
{
    const std::string root = relationship_kind_root(result_.model.kinds, kind);
    const auto dot = root.find(':');
    if (dot == std::string::npos) {
        return std::nullopt;
    }
    std::string library = builtin_library_of(root);
    if (library.empty()) {
        return std::nullopt;
    }
    const Json* bundle = library::builtin_bundle(library);
    const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
    std::string id = root.substr(dot + 1);
    const Json* entry = kinds && kinds->is_object() ? kinds->get(id) : nullptr;
    if (!entry || !entry->is_object()) {
        return std::nullopt;
    }
    return LibraryKind { std::move(library), root.substr(0, dot), std::move(id), entry };
}

const Lowering::Owns* Lowering::owns_of(const Element& owner) const
{
    auto [it, inserted] = owns_by_kind_.try_emplace(owner.kind);
    if (inserted) {
        auto kind = library_kind(owner.kind);
        const Json* list = kind ? kind->entry->get("owns") : nullptr;
        if (list && list->is_array()) {
            it->second = Owns { std::move(*kind), list };
        }
    }
    return it->second ? &*it->second : nullptr;
}

bool Lowering::owns_kind(const Owns& owns, const Element& child) const
{
    auto kind = library_kind(child.kind);
    if (!kind || kind->library != owns.kind.library) {
        return false;
    }
    const Json* kinds = library::builtin_bundle(kind->library)->get("kinds");
    std::set<std::string, std::less<>> seen;
    for (std::string k = kind->id; !k.empty() && seen.insert(k).second;) {
        for (const Json& listed : owns.list->as_array()) {
            if (listed.is_string() && listed.as_string() == k) {
                return true;
            }
        }
        // The kind it is built on is its `kind` (`usertask` is a `task`); `base` names the shape it
        // is drawn as, and counts only where it names one of the library's kinds.
        const Json* entry = kinds->get(k);
        const Json* next = nullptr;
        for (const char* key : { "kind", "base" }) {
            if (const Json* v = entry && entry->is_object() ? entry->get(key) : nullptr;
                !next && v && v->is_string() && kinds->get(v->as_string())) {
                next = v;
            }
        }
        k = next ? next->as_string() : std::string();
    }
    return false;
}

const Element* Lowering::allowed_owner(
    const std::optional<ElementId>& id, const Element& child) const
{
    const auto& elements = result_.model.elements;
    for (const Element* e = id ? elements.find(*id) : nullptr; e;
        e = e->parent ? elements.find(*e->parent) : nullptr) {
        const Owns* owns = owns_of(*e);
        if (!owns || owns_kind(*owns, child)) {
            return e;
        }
    }
    return nullptr;
}

void Lowering::check_owned_kinds()
{
    const Model& m = model();
    for (const Element& element : m.elements) {
        const Element* parent = model_element(element.parent);
        auto src = result_.source_map.elements.find(element.id);
        if (src == result_.source_map.elements.end()) {
            continue;
        }
        if (parent) {
            if (const Owns* owns = owns_of(*parent); owns && !owns_kind(*owns, element)) {
                std::string listed;
                for (const Json& k : owns->list->as_array()) {
                    if (k.is_string()) {
                        listed += (listed.empty() ? "" : ", ") + owns->kind.alias + ':'
                            + k.as_string();
                    }
                }
                const std::string root = owns->kind.alias + ':' + owns->kind.id;
                const std::string what
                    = parent->kind == root ? root : parent->kind + " (a " + root + ")";
                // Where it goes instead: the nearest element above that may own it, and the group's
                // name as it resolves from there.
                const Element* to = allowed_owner(parent->parent, element);
                const std::string group = to ? parent->id.substr(to->id.size() + 1) : parent->id;
                const std::string where
                    = to ? "in " + std::string(last_name(to->id)) : "at the top of the model";
                const std::string local(last_name(element.id));
                report(Severity::Error, src->second.name,
                    "A " + what + " owns only " + listed + ", so " + local + " cannot be inside "
                        + std::string(last_name(parent->id)) + ": declare it " + where
                        + " and write `" + local + " = … in " + group + "`");
            }
        }
        if (element.member_of.empty()) {
            continue;
        }
        Span at = src->second.name;
        for (const auto& c : src->second.clauses) {
            if (c.kind == ClauseSource::Kind::In) {
                at = c.span;
            }
        }
        std::vector<const Element*> listing; // the groups it is in that own only some kinds
        for (const auto& g : element.member_of) {
            if (const Element* group = m.elements.find(g); group && owns_of(*group)) {
                listing.push_back(group);
            }
        }
        // A group lists only what its owner holds directly: an element of another pool, of a
        // sub-process, or of the model is not in it (BPMN: a lane set divides its own process).
        const Element* own = allowed_owner(element.parent, element);
        for (const Element* group : listing) {
            const Element* owner = allowed_owner(group->parent, element);
            if (owner == own) {
                continue;
            }
            const std::string gn(last_name(group->id)), en(last_name(element.id));
            if (owner) {
                report(Severity::Warning, at,
                    gn + " is part of " + std::string(last_name(owner->id)) + ", so " + en
                        + " is in it only when declared directly inside "
                        + std::string(last_name(owner->id)) + ": declare it there, or leave out "
                        + gn);
            } else {
                report(Severity::Warning, at,
                    gn + " is at the top of the model, so " + en
                        + " is in it only when declared at the top of the model: declare it there, "
                          "or leave out "
                        + gn);
            }
        }
        for (std::size_t i = 0; i < listing.size(); ++i) {
            for (std::size_t j = 0; j < listing.size(); ++j) {
                if (i == j) {
                    continue;
                }
                const Element& a = *listing[i];
                const Element& b = *listing[j];
                const std::string an(last_name(a.id)), bn(last_name(b.id));
                if (inside(a, b.id)) {
                    report(Severity::Warning, at,
                        "in " + an + " already puts it in " + bn + ", which holds " + an
                            + ": leave out " + bn);
                } else if (i < j && !inside(b, a.id)
                    && allowed_owner(a.parent, element) == allowed_owner(b.parent, element)) {
                    // Two groups of one owner, neither holding the other: they lie in different
                    // groups of the set they meet in (sales.desk and billing both divide shop).
                    const Element* common = model_element(a.parent);
                    while (common && !inside(b, common->id)) {
                        common = model_element(common->parent);
                    }
                    report(Severity::Warning, at,
                        an + " and " + bn + " divide the same "
                            + (common ? std::string(last_name(common->id)) : std::string("model"))
                            + ": it can be in one of them");
                }
            }
        }
    }
}

void Lowering::check_names_are_not_kinds(const NameSet& in_use)
{
    // What the word is, for the message; nothing when it is no kind's name (is_kind_name).
    auto kind_of = [&](std::string_view name) -> std::optional<std::string> {
        if (!result_.model.is_kind_name(name, in_use)) {
            return std::nullopt;
        }
        if (name == kTagKeyword) {
            return "starts a tag in a selector";
        }
        if (name == kRelationshipBase) {
            return "is the word for every relationship";
        }
        if (name == kAsyncKind) {
            return "is the built-in relationship kind, written ->>";
        }
        if (std::ranges::find(kBuiltinKinds, name) != std::end(kBuiltinKinds)) {
            return "is a built-in kind";
        }
        if (name == kNoteBase) {
            return "is the base of the kinds drawn as a note";
        }
        if (const KindDef* k = find_kind(result_.model.kinds, name)) {
            return k->imported_from ? "is a kind " + shown(*k->imported_from) + " declares"
                                    : "is a kind this file declares";
        }
        if (const LibraryUse* u = library_use(name); u && u->imported_from) {
            return "is the alias of a library " + shown(*u->imported_from) + " uses";
        }
        if (used_alias(name)) {
            return "is the alias of a library this file uses";
        }
        return "is a kind in this file";
    };
    auto quoted = [](std::string_view name) { return "\"" + std::string(name) + "\" "; };
    // What an import brought, said at the `import` that brought it: a name there may be a
    // kind here, or in another import.
    auto imported
        = [&](const std::optional<std::string>& from, std::string_view id, std::string_view what) {
              if (!from) {
                  return;
              }
              auto at = import_at_.find(*from);
              if (at == import_at_.end()) {
                  return;
              }
              std::string_view name = last_name(id);
              // The imported file said so already of its own kinds and the built-in ones.
              const KindDef* k = find_kind(result_.model.kinds, name);
              const LibraryUse* u = k ? nullptr : library_use(name);
              const std::optional<std::string>* origin = k ? &k->imported_from
                  : u                                      ? &u->imported_from
                                                           : nullptr;
              if (!origin || *origin == from) {
                  return;
              }
              // Nor of a kind its own imports declare, which it said so of as well.
              if (*origin && imports_) {
                  auto read = imports_->read.find(*from);
                  if (read != imports_->read.end()
                      && std::ranges::find(read->second->imported_files, **origin)
                          != read->second->imported_files.end()) {
                      return;
                  }
              }
              if (auto is = kind_of(name)) {
                  report(Severity::Error, at->second,
                      quoted(id) + "in " + shown(*from) + " " + *is + ", so it cannot name "
                          + std::string(what) + ": give one of them another name");
              }
          };
    if (!import_at_.empty()) {
        for (const auto& e : result_.model.elements) {
            imported(e.imported_from, e.id, "an element");
        }
        for (const auto& sc : result_.model.scenarios) {
            imported(sc.imported_from, sc.id, "a scenario");
        }
        for (const auto& r : result_.model.relationships) {
            if (is_name(r.id)) {
                imported(r.imported_from, r.id, "a line");
            }
        }
    }
    for (const auto& [id, src] : result_.source_map.elements) {
        std::string_view name = last_name(id);
        if (auto what = kind_of(name)) {
            report(Severity::Error, src.name,
                quoted(name) + *what
                    + ", so it cannot name an element: give the element another name");
        }
    }
    for (const auto& [id, src] : result_.source_map.scenarios) {
        std::string_view name = last_name(id);
        if (auto what = kind_of(name)) {
            report(Severity::Error, src.name,
                quoted(name) + *what
                    + ", so it cannot name a scenario: give the scenario another name");
        }
    }
    for (const auto& [id, src] : result_.source_map.relationships) {
        if (!src.id) {
            continue;
        }
        // (A line named as an element is lowered with the id its ends give it, and said so.)
        if (auto what = kind_of(id)) {
            report(Severity::Error, *src.id,
                "\"" + id + "\" " + *what + ", so it cannot name a line: name the line otherwise");
        }
    }
}

void Lowering::check_tag_blocks()
{
    const auto& styles = result_.model.styles;
    if (std::none_of(
            styles.begin(), styles.end(), [](const StyleRule& r) { return r.tag.has_value(); })) {
        return;
    }
    std::array<std::set<std::string_view, std::less<>>, 2> tags; // of elements, of lines
    for (const auto& e : result_.model.elements) {
        tags[0].insert(e.tags.begin(), e.tags.end());
    }
    for (const auto& r : result_.model.relationships) {
        tags[1].insert(r.tags.begin(), r.tags.end());
    }
    for (std::size_t i = 0; i < styles.size() && i < result_.source_map.styles.size(); ++i) {
        const StyleRule& rule = styles[i];
        if (!rule.tag || rule.imported_from) {
            continue; // an imported block is checked in its file
        }
        // A relationship kind's block without `relationship` is an error already; a block that
        // names a line picks by the lines' tags.
        const bool names_element = rule.kind && result_.model.elements.contains(*rule.kind);
        const bool names_line
            = rule.kind && !names_element && result_.model.relationships.contains(*rule.kind);
        if (rule.target == StyleTarget::Elements && rule.kind && !names_element && !names_line
            && names_relationship_kind(*rule.kind)) {
            continue;
        }
        const bool line = rule.target == StyleTarget::Relationships || names_line;
        const auto& have = tags[line ? 1 : 0];
        if (have.contains(*rule.tag)) {
            continue;
        }
        std::string hint;
        if (!line && !rule.kind && tags[1].contains(*rule.tag)) {
            hint = "; lines have it: write `style relationship tag \"" + *rule.tag + "\" { … }`";
        } else if (const auto near = closest(*rule.tag, have)) {
            hint = "; did you mean \"" + *near + "\"?";
        }
        report(Severity::Warning, result_.source_map.styles[i].selector,
            std::string("No ") + (line ? "line" : "element") + " has the tag \"" + *rule.tag
                + "\", so this style block applies to nothing" + hint);
    }
}

void Lowering::check_port_label_positions(const NameSet& in_use)
{
    // A port's name is drawn beside it whatever shape draws it, so no port's label goes by them.
    for (const LabelPosition& place : label_positions_) {
        const Element* e
            = in_use.contains(place.name) ? nullptr : result_.model.elements.find(place.name);
        if (!is_port(e ? e->kind : place.name)) {
            continue;
        }
        report(Severity::Warning, place.at,
            (place.name == kPortKind
                    ? "A port's name does not go by "
                    : "\"" + place.name + "\" is a port, so its name does not go by ")
                + place.key + ": it is beside the port, or inside its owner with `labelAt inside`");
    }
}

void Lowering::check_selector_kinds(const NameSet& in_use)
{
    // An element's own block: its shape against the element's kind, as a `shape` clause was.
    for (const auto& [index, shape, at] : rule_shapes_) {
        const auto& kind = result_.model.styles[index].kind;
        const Element* e = kind ? result_.model.elements.find(*kind) : nullptr;
        if (e && !in_use.contains(*kind)) {
            check_shape(e->kind, shape, at);
        }
    }
    for (const auto& side : rule_sides_) {
        const std::string& kind = *result_.model.styles[side.rule].kind;
        const Element* e = in_use.contains(kind) ? nullptr : result_.model.elements.find(kind);
        if (e ? is_port(e->kind) : is_port(kind)) {
            continue;
        }
        if (!e && !known_kind(kind)) {
            continue; // an unknown selector, reported already
        }
        // The example names one of the element's own ports when it has one.
        std::string port = e ? kind + ".http" : "api.http";
        if (e) {
            for (const auto& child : result_.model.elements) {
                if (child.parent == kind && is_port(child.kind)) {
                    port = child.id;
                    break;
                }
            }
        }
        report(Severity::Warning, side.at,
            "\"" + kind
                + "\" is not a port, so `side` does nothing here: give it to the port, as `style "
                + port + " { side " + side.value + " }`");
    }
    check_port_label_positions(in_use);
    const auto is_line_kind = [&](const KindDef& def) {
        return def.base && (*def.base == kRelationshipBase || names_relationship_kind(*def.base));
    };
    // Nothing reads where a line kind's look would put its label.
    for (const auto& align : kind_aligns_) {
        KindDef& def = result_.model.kinds.edit()[align.rule];
        if (is_line_kind(def)) {
            report(Severity::Warning, align.at,
                "A line kind's look does not place its label: write " + align.value
                    + " in `style relationship " + def.name + " { … }`");
            def.style.erase(align.value);
        }
    }
    // A kind of port carries where its ports' names go (layout and render read its look); nothing
    // reads a line kind's or another element kind's labelAt, so it is dropped with a warning.
    for (const auto& label : kind_label_ats_) {
        KindDef& def = result_.model.kinds.edit()[label.rule];
        const bool line_kind = is_line_kind(def);
        const bool port_kind = !line_kind && is_port(def.name);
        const bool line_word = is_line_spot(*label_spot_of(label.value));
        std::string message;
        if (line_kind) {
            message = line_word ? "A line kind's look does not place its label: write `style "
                                  "relationship "
                    + def.name + " { labelAt " + label.value + " }`"
                                : "labelAt " + label.value
                    + " places a port's name: remove it, and place a line's label at start, "
                      "middle or end in `style relationship "
                    + def.name + " { … }`";
        } else if (!port_kind) {
            message = "\"" + def.name + "\" is not a kind of port, so labelAt " + label.value
                + " does nothing here";
        } else if (line_word) {
            message = "\"" + def.name
                + "\" is a kind of port, not a line: a port's name goes inside or outside";
        }
        if (!message.empty()) {
            report(Severity::Warning, label.at, message);
            // Only the value the kind holds: an earlier labelAt its body overrode is not it.
            if (const std::string* now = def.style.find("labelAt"); now && *now == label.value) {
                def.style.erase("labelAt");
            }
        }
    }
    for (const auto& label : rule_label_ats_) {
        const StyleRule& rule = result_.model.styles[label.rule];
        const auto spot = label_spot_of(label.value);
        if (!spot) { // draw.io's numbers, for the line the block names
            if (!result_.model.relationships.contains(*rule.kind)
                && (in_use.contains(*rule.kind) || result_.model.elements.contains(*rule.kind))) {
                report(Severity::Warning, label.at,
                    "\"" + *rule.kind + "\" is not a line, so labelAt " + label.value
                        + " does nothing here");
            }
            continue;
        }
        // What the block picks: lines, ports, or other elements. `*` and a tag block for elements
        // may pick ports, so inside and outside are taken there.
        bool line = rule.target == StyleTarget::Relationships;
        bool port = false;
        const std::string what = rule.kind.value_or("");
        if (!line && rule.kind) {
            const std::string& kind = *rule.kind;
            const Element* e = in_use.contains(kind) ? nullptr : result_.model.elements.find(kind);
            if (e) {
                port = is_port(e->kind);
            } else if (result_.model.relationships.contains(kind)) {
                line = true;
            } else if (names_relationship_kind(kind)) {
                continue; // a relationship kind's block without `relationship`, an error already
            } else if (is_port(kind)) {
                port = true;
            } else if (!known_kind(kind)) {
                continue; // an unknown selector, reported already
            }
        } else if (!line && !is_line_spot(*spot)) {
            continue;
        }
        if (line ? is_line_spot(*spot) : port && !is_line_spot(*spot)) {
            continue;
        }
        std::string message;
        const std::string named = "\"" + what + "\"";
        if (line) {
            message = "labelAt " + label.value
                + " places a port's name: a line's label goes at start, middle or end";
        } else if (what.empty()) {
            message = "This block styles elements, not lines, so labelAt " + label.value
                + " does nothing here: write it in `style relationship { … }` or a line's own "
                  "block";
        } else if (is_line_spot(*spot)) {
            message = named
                + (port ? " is a port, not a line: a port's name goes inside or outside"
                        : " is not a line, so labelAt " + label.value + " does nothing here");
        } else {
            message = named + " is not a port, so labelAt " + label.value + " does nothing here";
        }
        report(Severity::Warning, label.at, message);
    }
    if (!rule_places_.empty()) {
        const NamedLooks looks(result_.model.styles);
        for (const auto& place : rule_places_) {
            const std::string& name = *result_.model.styles[place.rule].kind;
            const std::string& key = place.value;
            const Element* e = in_use.contains(name) ? nullptr : result_.model.elements.find(name);
            const bool line = !e && result_.model.relationships.contains(name);
            if (!e && !line && !known_kind(name)) {
                continue; // an unknown selector, reported already
            }
            std::string message;
            if (key == "labelOffset") {
                if (!line) {
                    message = "\"" + name + "\" is not a line, so labelOffset does nothing here";
                }
            } else if (!e) {
                message = "\"" + name + "\" is not an element, so " + key + " does nothing here";
            } else if (!e->parent || e->group) {
                message = "\"" + name + "\" is in "
                    + (e->parent ? "a group, which places it" : "no container") + ", so " + key
                    + " does nothing here";
            } else if (key == "anchorOffset" && !looks.find(*e, "anchor")) {
                message = "anchorOffset moves a box from its anchor, so it does nothing without "
                          "one: write `anchor 1, 0` too";
            }
            if (!message.empty()) {
                report(Severity::Warning, place.at, message);
            }
        }
    }
    for (const Node* node : relationship_selector_kinds_) {
        std::string kind = kind_text(*node);
        if (result_.model.relationships.contains(kind) && !names_relationship_kind(kind)) {
            report(Severity::Warning, span(*node),
                "`relationship` takes a relationship kind, and \"" + kind
                    + "\" is a line's name: write `style " + kind + " { … }`");
            continue;
        }
        check_relationship_kind(kind, span(*node), true);
    }
    if (selector_kinds_.empty() && theme_selector_kinds_.empty()) {
        return;
    }
    std::vector<std::string> kinds = builtin_kinds();
    for (const auto& k : result_.model.kinds) {
        kinds.push_back(k.name);
    }
    for (const auto& e : result_.model.elements) {
        if (std::find(kinds.begin(), kinds.end(), e.kind) == kinds.end()) {
            kinds.push_back(e.kind);
        }
    }
    // Worked out once, for the first `style note` rule.
    std::optional<bool> drawn_as_note;
    auto is_drawn_as_note = [&] {
        if (!drawn_as_note) {
            drawn_as_note = has_element_drawn_as_note(result_.model);
        }
        return *drawn_as_note;
    };
    for (const Node* node : selector_kinds_) {
        std::string kind = kind_text(*node);
        if (kind == kNoteBase) {
            if (!is_drawn_as_note()) {
                report(Severity::Warning, span(*node),
                    "No element is of a kind this document declares on note, so this style block "
                    "applies to nothing: a view's notes take their look from the theme's `style "
                    "note` or their own { … }, and a library's comment kinds from a rule that "
                    "names them (style uml:comment { … })");
            }
            continue;
        }
        bool is_kind = std::find(kinds.begin(), kinds.end(), kind) != kinds.end();
        // An element's id styles that one element, as it picks one in `include`.
        // No id is a kind's name (check_names_are_not_kinds), so the word is one or the other.
        if (result_.model.elements.contains(kind)) {
            // Renaming the element renames the selector only while no element or declaration uses
            // the name as a kind, as ChangeElementId decides.
            if (!in_use.contains(kind)) {
                referenced(*node, Endpoint { kind });
            }
            continue;
        }
        // So does a named relationship's.
        if (result_.model.relationships.contains(kind)) {
            continue;
        }
        // A relationship kind's rule says so after `relationship`, as `style relationship` does for
        // every line; without it the rule would style elements of a kind no element has.
        if (names_relationship_kind(kind)) {
            report(Severity::Error, span(*node),
                "A rule for a relationship kind starts with `relationship`: write `style "
                "relationship "
                    + kind + " { … }`");
            continue;
        }
        if (is_kind) {
            continue;
        }
        if (const auto why = left_out(kind, { })) { // a selector names an element by its whole id
            report(
                Severity::Warning, span(*node), *why + ", so this style block applies to nothing");
            continue;
        }
        unknown_selector_kind(kind, span(*node), kinds);
    }
    // A theme's rules name kinds and tags: the theme serves any document, whose ids it cannot know.
    kinds.emplace_back(kNoteBase); // so a misspelt `style nte` finds it
    for (const auto& [node, target] : theme_selector_kinds_) {
        std::string kind = kind_text(*node);
        if (result_.model.relationships.contains(kind)) {
            report(Severity::Error, span(*node),
                "\"" + kind
                    + "\" is a line's name, and a theme's rule names a kind: style the line in the "
                      "document");
            continue;
        }
        if (target == StyleTarget::Relationships) {
            check_relationship_kind(kind, span(*node), true);
            continue;
        }
        if (result_.model.elements.contains(kind)) {
            report(Severity::Error, span(*node),
                "\"" + kind
                    + "\" is an element's id, and a theme's rule names a kind: style the element "
                      "in the document");
            continue;
        }
        if (names_relationship_kind(kind)) {
            report(Severity::Error, span(*node),
                "A rule for a relationship kind starts with `relationship`: write `style "
                "relationship "
                    + kind + " { … }`");
            continue;
        }
        // `style note` colours a view's notes, and the elements of kinds built on note.
        if (kind != kNoteBase && std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) {
            unknown_selector_kind(kind, span(*node), kinds);
        }
    }
}

void Lowering::unknown_selector_kind(
    const std::string& kind, Span at, const std::vector<std::string>& kinds)
{
    if (auto dot = kind.find(':'); dot != std::string::npos) {
        if (!used_alias(kind.substr(0, dot))) {
            report(Severity::Warning, at, unimported_alias(kind.substr(0, dot)));
        }
        return;
    }
    auto near = closest(kind, kinds);
    report(Severity::Warning, at,
        "No element has the kind \"" + kind + "\", so this style block applies to nothing"
            + (near ? "; did you mean " + *near + "?" : ""));
}

bool Lowering::is_port(const std::string& kind)
{
    if (kind == kPortKind) {
        return true;
    }
    // Without a kind of its own or a library, a document has no other.
    return (!model().kinds.empty() || kind.find(':') != std::string::npos)
        && kind_table().is_port(kind);
}

const KindTable& Lowering::kind_table()
{
    // Lowering only adds kinds, so while the list is as long and in the same place it is the same.
    const std::span<const KindDef> kinds = model().kinds;
    if (!kind_table_ || kind_table_for_.data() != kinds.data()
        || kind_table_for_.size() != kinds.size()) {
        kind_table_.emplace(model().kinds, fact_kind_bases());
        kind_table_for_ = kinds;
    }
    return *kind_table_;
}

bool Lowering::can_contain(const std::string& kind) { return kind_table().can_contain(kind); }

void Lowering::removed_port_clause(const Node& node, const std::vector<std::string>& scope)
{
    const Node* name_node = node.child(NodeType::Name);
    if (!name_node) {
        return;
    }
    const std::string name(text(*name_node));
    if (scope.empty()) {
        report(Severity::Error, span(node),
            "A port sits on an element's edge: declare it in that element's body, as `api = "
            "component { "
                + name + " = port }`");
        return;
    }
    std::string message = "A port is a child of kind port: write `" + name + " = port`";
    if (const Node* side = node.child(NodeType::PortSide)) {
        message += ", and its side in a style block: `style " + join(scope, ".") + "." + name
            + " { side " + std::string(text(*side)) + " }`";
    }
    report(Severity::Error, span(node), message);
}

std::optional<GroupId> Lowering::group_decl(
    const Node& node, const std::vector<std::string>& scope, const std::optional<GroupId>& parent)
{
    const Node* label_node = node.child(NodeType::Label);
    const Node* body = node.child(NodeType::ModelBody);
    if (!label_node || !body) {
        return std::nullopt;
    }
    std::string name = unquote(text(*label_node));
    std::string base = parent ? *parent + "/" + name : join(with(scope, name), "/");
    std::string id = base;
    for (int n = 2; model().groups.contains(id); ++n) {
        id = base + "#" + std::to_string(n);
    }
    if (!apply(op::AddGroup { { id, name, parent } }, span(*label_node))) {
        return std::nullopt;
    }
    result_.source_map.groups[id] = { span(node), span(*label_node), span(*body) };
    return id;
}

bool Lowering::reads_as_multiplicity(std::string_view t)
{
    return !t.empty() && std::ranges::all_of(t, [](char c) {
        return (c >= '0' && c <= '9') || c == '*' || c == '.' || c == ',' || c == ' ' || c == 'n'
            || c == 'm' || c == 'N' || c == 'M';
    });
}

void Lowering::relationship_end(
    const Node& clause, RelationshipEnd& end, std::span<const FactSpec> facts)
{
    const std::string_view keyword = text(*clause.first_child());
    enum Fact : unsigned { Multiplicity, Navigable, Composite, Shared, Owned, Count };
    std::bitset<Count> said;
    auto once = [&](const Node& fact, Fact f) {
        if (said[f]) {
            report(Severity::Warning, span(fact),
                "`" + std::string(text(fact)) + "` is already said for this end");
        }
        said[f] = true;
    };
    // The text of a fact or a role, or nothing for an empty one, which says nothing.
    auto value_of = [&](const Node& at, const Node* value) -> std::optional<std::string> {
        std::string v = unquote(text(*value));
        if (v.empty()) {
            report(Severity::Warning, span(at),
                "`" + std::string(text(at)) + "` is empty and says nothing; remove it");
            return std::nullopt;
        }
        return v;
    };
    bool role_written = false;
    std::string_view previous; // the fact before, by its first word
    bool fact_value = false; // the next word is the value of a line's fact written here
    for (const auto& c : clause.children) {
        if (c.type == NodeType::String) {
            role_written = true;
            if (auto role = value_of(c, &c)) {
                end.role = role;
            }
            continue;
        }
        if (c.type != NodeType::EndFact || !c.first_child()) {
            continue;
        }
        const Node& first = *c.first_child();
        if (first.type == NodeType::String && previous == "multiplicity"
            && reads_as_multiplicity(unquote(text(first)))) {
            // `source multiplicity "1" "*"`: the old clause's two ends, written on one.
            report(Severity::Error, span(c),
                "An end has one multiplicity; the other end's goes in `"
                    + std::string(keyword == "source" ? "target" : "source") + " multiplicity "
                    + std::string(text(first)) + "`");
            previous = { };
            continue;
        }
        if (first.type == NodeType::String) {
            // A text after the facts: a role in the wrong place, or a second one.
            report(Severity::Error, span(c),
                role_written
                    ? "An end has one role, right after `" + std::string(keyword) + "`"
                    : "An end's role goes right after `" + std::string(keyword) + "`: write `"
                        + std::string(keyword) + " " + std::string(text(first)) + " …`");
            if (!role_written) {
                if (auto role = value_of(c, &first)) {
                    end.role = role;
                }
            }
            role_written = true;
            previous = { };
            continue;
        }
        if (std::exchange(fact_value, false)) {
            continue; // the value of a line's fact, said above
        }
        const std::string_view word = text(first);
        previous = word;
        const Node* value = c.child(NodeType::String);
        if (word == "multiplicity" || word == "qualifier") {
            if (!value) {
                report(Severity::Error, span(c),
                    "`" + std::string(word) + "` takes its text in quotes: `" + std::string(word)
                        + (word == "multiplicity" ? " \"1..*\"`" : " \"id: UUID\"`"));
                continue;
            }
            auto v = value_of(c, value);
            if (word == "multiplicity") {
                once(c, Multiplicity);
                if (v) {
                    end.multiplicity = std::move(v);
                }
            } else if (v) {
                end.qualifiers.push_back(std::move(*v));
            }
        } else if (word == "navigable" || word == "not") {
            if (word == "not" && c.children.size() < 2) {
                report(Severity::Error, span(c), "`not` takes `navigable`: write `not navigable`");
                continue;
            }
            const bool navigable = word == "navigable";
            if (end.navigable && *end.navigable != navigable) {
                report(Severity::Error, span(c),
                    "An end is navigable or not navigable, not both; the last one wins");
            } else {
                once(c, Navigable);
            }
            end.navigable = navigable;
        } else if (word == "composite" || word == "shared") {
            const Aggregation a
                = word == "composite" ? Aggregation::Composite : Aggregation::Shared;
            if (end.aggregation != Aggregation::None && end.aggregation != a) {
                report(Severity::Error, span(c),
                    "An end is composite or shared, not both; the last one wins");
            } else {
                once(c, word == "composite" ? Composite : Shared);
            }
            end.aggregation = a;
        } else if (word == "owned") {
            once(c, Owned);
            end.owned = true;
        } else {
            static constexpr std::array<std::string_view, 7> kFacts { "multiplicity", "navigable",
                "not", "composite", "shared", "owned", "qualifier" };
            std::string message = "An end says no `" + std::string(word) + "`";
            if (const FactSpec* spec = find_fact_spec(facts, word)) {
                message = "`" + std::string(word) + "` is a fact of the line: write it before `"
                    + std::string(keyword) + "`, or on a line indented under the line's head";
                fact_value = spec->type != FactType::Text && !c.child(NodeType::String);
            } else if (auto near = closest(std::string(word), kFacts)) {
                message += "; did you mean `" + *near + "`?";
            } else if (c.child(NodeType::String) && is_compartment_name(word)) {
                // `attribute "x"` after the facts: a compartment's line, which a line has none of.
                message = "A line has no compartments: \"" + std::string(word)
                    + "\" adds a line to an element's compartment";
            } else {
                message += ": it says a role, `multiplicity \"…\"`, `navigable`, `not navigable`, "
                           "`composite`, `shared`, "
                           "`owned` or `qualifier \"…\"`";
            }
            report(Severity::Error, span(c), message);
        }
    }
}

void Lowering::check_against_preset(const Relationship& r, const EndClauses& source_clause,
    const EndClauses& target_clause, Span at)
{
    if (!r.kind || (r.source_end.empty() && r.target_end.empty())) {
        return;
    }
    // The same for every line of the kind, so worked out once per kind.
    auto found = kind_ends_.find(*r.kind);
    if (found == kind_ends_.end()) {
        const std::string root = relationship_kind_root(result_.model.kinds, *r.kind);
        const std::string library = builtin_library_of(root);
        found = kind_ends_
                    .emplace(*r.kind,
                        library.empty() ? std::nullopt
                                        : library::builtin_relationship_ends(library,
                                              std::string_view(root).substr(root.find(':') + 1)))
                    .first;
    }
    if (!found->second) {
        return;
    }
    const auto& [source_preset, target_preset] = *found->second;
    for (const auto& [side, end, clause, preset] :
        { std::tuple { "source", &r.source_end, &source_clause, &source_preset },
            std::tuple { "target", &r.target_end, &target_clause, &target_preset } }) {
        const bool aggregation = preset->aggregation != Aggregation::None
            && end->aggregation != Aggregation::None && end->aggregation != preset->aggregation;
        const bool navigable
            = preset->navigable && end->navigable && *end->navigable != *preset->navigable;
        if (!aggregation && !navigable) {
            continue;
        }
        std::string says;
        if (aggregation) {
            says = preset->aggregation == Aggregation::Composite ? "composite" : "shared";
        }
        if (navigable) {
            says += std::string(says.empty() ? "" : " and ")
                + (*preset->navigable ? "navigable" : "not navigable");
        }
        const Node* said_by = aggregation ? clause->aggregation : clause->navigable;
        report(Severity::Warning, said_by ? span(*said_by) : at,
            "`" + *r.kind + "` makes its " + side + " end " + says
                + "; this line says otherwise there, and the line's own fact wins");
    }
}

void Lowering::check_style_over_ends(
    const Relationship& r, const EndClauses& source_clause, const EndClauses& target_clause)
{
    if ((!source_clause.aggregation && !source_clause.navigable && !target_clause.aggregation
            && !target_clause.navigable)
        || !is_drawio_theme(model().theme, model().themes)) {
        return;
    }
    if (!imported_looks_) {
        imported_looks_.emplace(
            model().styles, model().kinds, library::builtin_kind_bases(model().libraries));
    }
    const std::optional<Style> look = imported_looks_->look(r, std::nullopt);
    if (!look) {
        return;
    }
    Style ends_look;
    put_end_arrows(ends_look, r.source_end, r.target_end);
    for (const auto& [side, arrow, fill, clause] :
        { std::tuple { "source", "startArrow", "startFill", &source_clause },
            std::tuple { "target", "endArrow", "endFill", &target_clause } }) {
        const Node* said_by = clause->aggregation ? clause->aggregation : clause->navigable;
        if (!said_by) {
            continue;
        }
        // A fill matters only to a diamond.
        std::vector<std::string_view> keys;
        for (const auto& [key, checked] :
            { std::pair { arrow, true }, std::pair { fill, clause->aggregation != nullptr } }) {
            if (!checked) {
                continue;
            }
            const std::string* set = look->find(key);
            if (!set || set->empty()) {
                continue;
            }
            const std::string* drawn = ends_look.find(key);
            if (drawn && *drawn == *set) {
                continue;
            }
            keys.emplace_back(key);
        }
        if (keys.empty()) {
            continue;
        }
        const bool both = keys.size() == 2;
        report(Severity::Warning, span(*said_by),
            "This line's style blocks set `" + std::string(keys[0])
                + (both ? "` and `" + std::string(keys[1]) : "") + "` at its " + side
                + " end, which hides what the end says; take " + (both ? "them" : "it")
                + " out of the blocks to draw the end");
    }
}

bool Lowering::relationship(const Node& node, const std::vector<std::string>& scope, bool last)
{
    auto names = node.all(NodeType::QualifiedName);
    const Node* arrow_node = node.child(NodeType::Arrow);
    if (names.size() < 2 || !arrow_node) {
        return true;
    }
    std::vector<Endpoint> ends;
    for (const Node* end : { names[0], names[1] }) {
        if (library_spelled(*end) || dotted_library_names_.contains(end->from)) {
            // The old spelling (`uml.class`) is reported once, as such.
            if (!dotted_library_names_.contains(end->from)) {
                report(Severity::Error, span(*end), not_an_element(*end));
            }
            if (!ends.empty()) {
                referenced(*names[0], ends[0]);
            }
            return true;
        }
        auto path = *qualified(end);
        auto found = resolve(path, scope);
        if (!found && path.size() == 1 && names_a_line(path[0])) {
            // An element's name wins; else the end is the line of that name (`audit -> enrol`).
            if (!model().relationships.contains(path[0])) {
                if (!last) {
                    return false;
                }
                report(Severity::Error, span(*end), line_not_lowered(path[0], node));
                if (!ends.empty()) {
                    referenced(*names[0], ends[0]);
                }
                return true;
            }
            Endpoint line;
            line.relationship = path[0];
            found = std::move(line);
        }
        if (!found) {
            report(Severity::Error, span(*end), unknown_element(written(*end), scope, true, true));
            // The end that resolved is still a reference, so a rename of it reaches this line.
            if (!ends.empty()) {
                referenced(*names[0], ends[0]);
            }
            return true;
        }
        ends.push_back(*found);
    }
    referenced(*names[0], ends[0]);
    referenced(*names[1], ends[1]);
    std::string_view arrow = text(*arrow_node->first_child());
    const Node* label_node = node.child(NodeType::Label);
    Relationship r;
    if (arrow == "-->") {
        // Kept, as the asynchronous flow it most likely means, so what names it still finds it.
        report(Severity::Error, span(*arrow_node),
            "--> is a sequence's reply; write ->> for an asynchronous flow or -> for a plain "
            "arrow");
        r.kind = std::string(kAsyncKind);
    } else if (arrow == "->>") {
        r.kind = std::string(kAsyncKind);
    } else if (const Node* kind = arrow_node->child(NodeType::QualifiedName)) {
        r.kind = written(*kind);
        check_relationship_kind(*r.kind, span(*kind), false);
    }
    r.bidirectional = arrow == "<->" || arrow == "<-[";
    r.source = ends[0];
    r.target = ends[1];
    NodeTypeSet seen;
    members_as_facts(node, nullptr, [&]() -> const KnownFacts& { return line_known(r); });
    const Node* look = nullptr; // `style "…"`
    const Node* style_node = nullptr;
    bool source_end_seen = false;
    bool target_end_seen = false;
    std::vector<const Node*> line_in; // its `in` clauses: the last that names a group counts
    EndClauses source_clause; // which `source …` and `target …` said what, for messages
    EndClauses target_clause;
    for (const auto& c : node.children) {
        const Node* value = c.last_child();
        if (c.type == NodeType::On && value == c.first_child()) {
            report(Severity::Error, span(c), "\"on\" belongs to an element, not to a line");
            continue;
        }
        if (c.type == NodeType::In && value == c.first_child()) {
            report(Severity::Error, span(c),
                "`in` names the groups this line belongs to, on the same line: in byMedium");
            continue;
        }
        if (c.type == NodeType::End && value == c.first_child()
            && value->type == NodeType::Keyword) {
            report_after_in(node, c, Severity::Warning,
                "`" + std::string(text(c)) + "` says nothing about the end: give it a role (`"
                    + std::string(text(c))
                    + " \"owner\"`) or a fact, such as multiplicity \"1\", or remove it");
            continue;
        }
        // A clause without its value says nothing, except a stray fact or the old multiplicity,
        // which get their messages below.
        if (!value
            || (value == c.first_child() && c.type != NodeType::End
                && c.type != NodeType::Multiplicity)) {
            continue;
        }
        switch (c.type) {
        case NodeType::Classifier:
            r.classifiers.push_back(unquote(text(*value)));
            if (r.kind) {
                check_line_classifier(*r.kind, r.classifiers.back(), span(c));
            }
            break;
        case NodeType::Prop:
            prop(c, r.properties, node, true);
            break;
        case NodeType::Tag:
            r.tags.push_back(unquote(text(*value)));
            break;
        case NodeType::StyleProp:
            check_repeated(c, seen);
            style_node = value;
            look = &c;
            break;
        case NodeType::Shape:
        case NodeType::Description:
            report(Severity::Warning, span(c),
                "\"" + std::string(text(*c.first_child())) + "\" is ignored on relationships");
            break;
        case NodeType::Multiplicity: {
            // The old spelling of both ends at once: still read, so the drawing stays, with an
            // error that shows the ends to write.
            auto written = c.all(NodeType::String);
            if (written.size() < 2) {
                // One value is either end's: the reader says which.
                const std::string said = written.empty() ? "…" : unquote(text(*written[0]));
                report(Severity::Error, span(c),
                    "Each end says its own multiplicity: write `source multiplicity " + quote(said)
                        + "` or `target multiplicity " + quote(said) + "`");
                break;
            }
            auto end_text = [&](const Node* n) -> std::optional<std::string> {
                std::string t = unquote(text(*n));
                if (t.empty()) {
                    return std::nullopt;
                }
                return t;
            };
            auto source = end_text(written[0]);
            auto target = end_text(written[1]);
            if (source) {
                r.source_end.multiplicity = source;
            }
            if (target) {
                r.target_end.multiplicity = target;
            }
            if (!source && !target) {
                report(Severity::Error, span(c),
                    "Each end says its own multiplicity now, and this clause says none: remove it");
            } else {
                report(Severity::Error, span(c),
                    "Each end says its own multiplicity now: write "
                        + ends_spelling(source, target));
            }
            break;
        }
        case NodeType::In:
            line_in.push_back(&c);
            break;
        case NodeType::End: {
            if (c.first_child()->type != NodeType::Keyword) {
                // A fact without its end: still read, at neither end.
                const std::string fact(text(*c.first_child()));
                report_after_in(node, c, Severity::Error,
                    "`" + fact
                        + "` says what a line says about one of its ends, on that end's line: "
                          "write `source … "
                        + fact + "` or `target … " + fact + "`");
                break;
            }
            const bool source = text(*c.first_child()) == "source";
            if (std::exchange(source ? source_end_seen : target_end_seen, true)) {
                report(Severity::Warning, span(c),
                    "`" + std::string(text(*c.first_child()))
                        + "` is already said here; write each end once, with all its facts");
            }
            RelationshipEnd& end = source ? r.source_end : r.target_end;
            const auto aggregation_before = end.aggregation;
            const auto navigable_before = end.navigable;
            relationship_end(c, end, line_known(r).specs);
            EndClauses& said = source ? source_clause : target_clause;
            if (end.aggregation != aggregation_before) {
                said.aggregation = &c;
            }
            if (end.navigable != navigable_before) {
                said.navigable = &c;
            }
            break;
        }
        case NodeType::Member:
            report(Severity::Error, span(c),
                "A line has no compartments: \"" + std::string(text(*c.first_child()))
                    + "\" adds a line to an element's compartment");
            break;
        case NodeType::On:
            report(Severity::Error, span(c),
                "\"" + std::string(text(*c.first_child()))
                    + "\" belongs to an element, not to a line");
            break;
        case NodeType::Fact:
            fact_clause(c, r.facts);
            break;
        default:
            break;
        }
    }
    // Every `in` is checked, in the order written; the last that names a group counts.
    std::optional<std::size_t> counted_in;
    for (std::size_t i = 0; i < line_in.size(); ++i) {
        if (auto groups = groups_in(*line_in[i], scope, { }, line_known(r).specs, "the line");
            !groups.empty()) {
            counted_in = i;
            r.member_of = std::move(groups);
        }
    }
    if (!line_in.empty()) {
        report_repeats(line_in, counted_in.value_or(line_in.size() - 1), "in");
    }
    check_against_preset(r, source_clause, target_clause, span(node));
    const auto clauses_of_facts = fact_or_prop(node);
    // `name = a -> b` names the relationship; otherwise the id comes from its endpoints.
    const Node* id_node = node.child(NodeType::Name);
    // An element's id names the element: the line takes the id from its ends instead, so no model
    // holds a line and an element of one id.
    const bool clash = id_node && model().elements.contains(text(*id_node));
    if (clash) {
        const Element* had = model().elements.find(text(*id_node));
        const std::string name(text(*id_node));
        report(Severity::Error, span(*id_node),
            had && had->imported_from
                ? declared_in_import("Line", name, Taken { "Element", &*had->imported_from })
                : "\"" + name
                    + "\" is an element's id, so it cannot name a line: name the line otherwise");
    }
    const bool named = id_node && !clash;
    if (named) {
        r.id = std::string(text(*id_node));
    } else {
        int index = 1;
        while (model().relationships.contains(relationship_id(r.source, r.target, index))) {
            ++index;
        }
        r.id = relationship_id(r.source, r.target, index);
    }
    if (look) {
        if (old_drawio_import(*look, r.properties)) {
            // Reported once for the document.
        } else if (named) {
            looks_on_declaration(*look, r.id, std::nullopt, style_node);
        } else if (!clash) {
            report(Severity::Error, span(*look),
                "A look goes in a style rule, not on the line: name the line (`name = a -> b`) and "
                "write "
                "`style name { … }`");
        }
    }
    check_style_over_ends(r, source_clause, target_clause);
    if (label_node) {
        r.label = unquote(text(*label_node));
    }
    std::string id = r.id;
    if (auto had = id_node ? imported_name(id) : std::nullopt) {
        report(Severity::Error, span(*id_node), declared_in_import("Line", id, *had));
        return true;
    }
    if (apply(op::AddRelationship { std::move(r) }, id_node ? span(*id_node) : span(node))) {
        RelationshipSource src;
        src.decl = span(node);
        src.target = span(*names[1]);
        src.source = span(*names[0]);
        src.arrow = span(*arrow_node);
        src.scope = scope;
        if (label_node) {
            src.label = span(*label_node);
        }
        if (id_node) {
            src.id = span(*id_node); // where a rename writes, with an element's name too
        }
        src.clauses = clauses(node);
        result_.source_map.relationships[id] = std::move(src);
        if (clauses_of_facts && (*clauses_of_facts == NodeType::Fact || props_may_be_facts_)) {
            pending_facts_.push_back(
                { id, true, *clauses_of_facts == NodeType::Fact, &node, scope });
        }
    }
    return true;
}

void Lowering::lower_lines()
{
    std::vector<std::size_t> waiting;
    for (std::size_t i = 0; i < pending_.size(); ++i) {
        if (!relationship(*pending_[i].node, pending_[i].scope)) {
            waiting.push_back(i);
        }
    }
    if (waiting.empty()) {
        return;
    }
    while (!waiting.empty()) {
        std::vector<std::size_t> later;
        for (std::size_t i : waiting) {
            if (!relationship(*pending_[i].node, pending_[i].scope)) {
                later.push_back(i);
            }
        }
        if (later.size() == waiting.size()) {
            // Lines that end on each other, or on a line left out: each says why.
            for (std::size_t i : later) {
                if (const Node* name = pending_[i].node->child(NodeType::Name)) {
                    waiting_lines_.emplace(text(*name));
                }
            }
            for (std::size_t i : later) {
                relationship(*pending_[i].node, pending_[i].scope, true);
            }
            break;
        }
        waiting = std::move(later);
    }
    lines_in_source_order();
}

std::string Lowering::line_not_lowered(const std::string& name, const Node& node) const
{
    const Node* own = node.child(NodeType::Name);
    const bool loop = own && text(*own) == name;
    if (loop || waiting_lines_.contains(name)) {
        return "A line cannot end on itself, or on a line that ends on it (\"" + name + "\")";
    }
    return "\"" + name + "\" is a line with an error, so this line, which ends on it, is left out";
}

void Lowering::lines_in_source_order()
{
    const auto& sources = result_.source_map.relationships;
    std::vector<OrderedMap<Relationship>::Ptr> lines;
    for (const auto& r : model().relationships) {
        lines.push_back(model().relationships.get(r.id));
    }
    auto at = [&](const OrderedMap<Relationship>::Ptr& r) {
        auto it = sources.find(r->id);
        return it == sources.end() ? std::uint32_t { 0 } : it->second.decl.from;
    };
    std::stable_sort(
        lines.begin(), lines.end(), [&](const auto& a, const auto& b) { return at(a) < at(b); });
    OrderedMap<Relationship> ordered;
    for (auto& r : lines) {
        std::string id = r->id;
        ordered.set(std::move(id), std::move(r));
    }
    model().relationships = std::move(ordered);
}

} // namespace dd::dsl::lowering
