// The lowering of a text (lowering.hpp), phase by phase. Kinds: `kind` definitions, their bases and
// compartments, and the library names written with a dot.

#include "lowering.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/library/builtin.hpp"

namespace dd::dsl::lowering {

std::string Lowering::written(const Node& node) const
{
    std::string out;
    out.reserve(text(node).size());
    bool first = true;
    for (const auto& part : node.children) {
        if (part.type == NodeType::Identifier) {
            out += text(part);
        } else if (part.type == NodeType::Punct) {
            const bool library = first && text(part) == "."
                && (used_alias(out) || dotted_library_names_.contains(node.from));
            out += library ? std::string_view(":") : text(part);
            first = false;
        }
    }
    return out;
}

void Lowering::dotted_library_names(const Node& node, const Node* parent)
{
    if (node.type == NodeType::ElementKind || node.type == NodeType::QualifiedName) {
        const Node* first = node.first_child();
        const Node* punct = node.child(NodeType::Punct);
        if (!first || first->type != NodeType::Identifier || !punct || text(*punct) != ".") {
            return;
        }
        const NodeType around = parent ? parent->type : NodeType::Document;
        // A look's value is a library's name only after `shape`; `fontFamily Helvetica.Neue` is
        // not.
        if (around == NodeType::StyleDecl) {
            const Node* key = parent->child(NodeType::Name);
            if (!key || text(*key) != "shape") {
                return;
            }
        }
        const bool only_a_kind = node.type == NodeType::ElementKind
            ? around == NodeType::ElementDecl || around == NodeType::KindBase
            : around == NodeType::Arrow || around == NodeType::Shape
                || around == NodeType::ThemeDecl || around == NodeType::ThemeBase
                || around == NodeType::NotationDecl || around == NodeType::StyleDecl;
        // The cheap tests first: an element's id (`shop.web`) is neither in a kind's place nor a
        // used alias, and counting the parts does not allocate.
        if ((only_a_kind || used_alias(text(*first)))
            && std::ranges::count(node.children, NodeType::Identifier, &Node::type) == 2) {
            dotted_library_names_.insert(node.from);
            report(Severity::Error, span(node),
                "\"" + std::string(text(node)) + "\" is written " + written(node)
                    + " now: a colon follows a library's alias, and a dot joins an element's id");
        }
        return;
    }
    for (const auto& child : node.children) {
        dotted_library_names(child, &node);
    }
}

void Lowering::kind_def(const Node& node)
{
    const Node* name_node = node.child(NodeType::Name);
    const Node* body = node.child(NodeType::KindBody);
    if (!name_node || !body) {
        return;
    }
    KindDef def;
    def.name = std::string(text(*name_node));
    if (def.name == kTagKeyword) {
        report(Severity::Error, span(*name_node),
            "\"tag\" starts a tag in a selector, so no rule could name the kind; give your kind "
            "another name");
        return;
    }
    if (def.name == "scenario") {
        report(Severity::Error, span(*name_node),
            "\"scenario\" declares a scenario; give your kind another name");
        return;
    }
    if (def.name == kNoteBase) {
        report(Severity::Error, span(*name_node),
            "\"note\" is the base of the kinds drawn as a note; give yours another name, built on "
            "it: kind remark = note { }");
        return;
    }
    if (is_builtin_kind(def.name) || def.name == kRelationshipBase || def.name == kAsyncKind) {
        report(Severity::Error, span(*name_node),
            "\"" + def.name + "\" is a built-in kind; give yours another name");
        return;
    }
    if (const KindDef* had = find_kind(model().kinds, def.name)) {
        report(Severity::Error, span(*name_node),
            had->imported_from ? declared_in_import("Kind", def.name, *had->imported_from)
                               : "Kind \"" + def.name + "\" is already declared");
        return;
    }
    KindSource src { span(node), span(*name_node), std::nullopt, span(*body), std::nullopt };
    if (const Node* base = node.child(NodeType::KindBase)) {
        if (const Node* kind = base->child(NodeType::ElementKind)) {
            def.base = kind_text(*kind);
            src.base = span(*kind);
        }
    }
    NodeTypeSet seen;
    BlockKeys said_keys;
    for (const auto& item : body->children) {
        if (item.type == NodeType::Compartment) {
            const Node* value = item.child(NodeType::Name);
            if (!value) {
                continue;
            }
            std::string name(text(*value));
            if (is_element_style_key(name)) {
                report(Severity::Error, span(*value),
                    "\"" + name
                        + "\" is a style key, so it cannot name a compartment; give it another "
                          "name");
            } else if (!is_compartment_name(name)) {
                report(Severity::Error, span(*value),
                    "\"" + name
                        + "\" is a word of the language, so it cannot name a compartment; give it "
                          "another name");
            } else if (std::find(def.compartments.begin(), def.compartments.end(), name)
                != def.compartments.end()) {
                report(Severity::Warning, span(item),
                    "Compartment \"" + name + "\" is declared twice; remove one");
            } else {
                def.compartments.push_back(std::move(name));
            }
            continue;
        }
        if (item.type == NodeType::Shape) {
            const Node* value = item.child(NodeType::QualifiedName);
            if (!value) {
                continue;
            }
            check_repeated(item, seen);
            def.shape = written(*value);
            src.shape = span(*value);
            continue;
        }
        if (item.type != NodeType::StyleDecl) {
            continue;
        }
        const Node* key = item.child(NodeType::Name);
        // `compartment "risk"` or `compartment a.b`: a compartment is named by one word.
        if (key && text(*key) == "compartment") {
            std::string written = decl_value(item).value_or("");
            std::replace(written.begin(), written.end(), '.', '_');
            report(Severity::Error, span(item),
                "A compartment is named by a word: write compartment "
                    + (is_compartment_name(written) ? written : "risk"));
            continue;
        }
        auto value = decl_value(item);
        if (!key || !value) {
            continue;
        }
        std::string k(text(*key));
        if (k == "shape") { // `shape "ellipse"`, quoted, is the shape clause too
            const Node* str = item.child(NodeType::String);
            // Only a name the clause could hold, so the printed `shape name` reads back the same.
            std::string_view raw = str ? text(*str) : std::string_view { };
            if (!str || raw.size() < 2 || raw.substr(1, raw.size() - 2) != *value
                || !is_qualified_name(*value)) {
                report(Severity::Error, span(*item.last_child()),
                    "A shape is a name, such as ellipse or c4:database");
                continue;
            }
            // Counted with the clause, so `shape a` then `shape "b"` warns as two clauses do.
            check_repeated(item, seen, NodeType::Shape);
            def.shape = std::move(*value);
            Span at = span(*str); // the name inside the quotes, as for the clause
            src.shape = Span { at.from + 1, at.to - 1 };
            continue;
        }
        if (item.child(NodeType::Error)) {
            continue; // an error already
        }
        const bool taken = check_block_entry(k, *value, span(*key), item);
        if (quoted_numbers(k, *value, span(*key), item, taken)) {
            continue;
        }
        if (taken && is_label_position(k)) {
            label_positions_.push_back({ def.name, k, span(*key) });
        }
        if (k == "labelAt" && is_label_spot(*value)) {
            // Judged once every kind is declared (check_selector_kinds).
            kind_label_ats_.push_back({ model().kinds.size(), *value, span(*key) });
        } else if ((k == "align" || k == "verticalAlign") && is_align_word(k, *value)
            && std::ranges::none_of(kind_aligns_, [&](const RuleSide& said) {
                   return said.rule == model().kinds.size() && said.value == k;
               })) { // once, and not for the word check_block_entry warns about
            kind_aligns_.push_back({ model().kinds.size(), k, span(*key) });
        }
        if (key_wins(said_keys, k, taken, item)) {
            def.style.set(std::move(k), std::move(*value));
        }
    }
    model().kinds.push_back(std::move(def));
    result_.source_map.kinds.push_back(src);
}

const Lowering::KindCompartments& Lowering::kind_compartments_of(const std::string& kind)
{
    auto it = kind_compartments_.find(kind);
    if (it == kind_compartments_.end()) {
        KindCompartments k { kind_compartments(kind), { } };
        if (!k.names) {
            k.declared = declared_compartments(model().kinds, kind);
        }
        it = kind_compartments_.emplace(kind, std::move(k)).first;
    }
    return it->second;
}

KindResolver Lowering::known_library_kinds() const
{
    return [this](const std::string& ref) -> std::optional<KindArt> {
        const auto dot = ref.find(':');
        if (dot == std::string::npos) {
            return std::nullopt;
        }
        const Json* manifest = known_manifest(std::string_view(ref).substr(0, dot));
        auto names = manifest
            ? library::manifest_kind_compartments(*manifest, std::string_view(ref).substr(dot + 1))
            : std::nullopt;
        if (!names) {
            return std::nullopt;
        }
        KindArt art { };
        for (auto& name : *names) {
            KindCompartment c { };
            c.name = std::move(name);
            art.compartments.push_back(std::move(c));
        }
        return art;
    };
}

KindResolver Lowering::builtin_library_kinds() const
{
    return [this](const std::string& ref) -> std::optional<KindArt> {
        const auto dot = ref.find(':');
        const std::string library = builtin_library_of(ref);
        const std::string_view id = std::string_view(ref).substr(dot + 1);
        if (dot == std::string::npos || library.empty()
            || !library::builtin_kind_ids(library).contains(id)) {
            return std::nullopt;
        }
        KindArt art { };
        for (auto& name : library::builtin_kind_compartments(library, id)) {
            KindCompartment c { };
            c.name = std::move(name);
            art.compartments.push_back(std::move(c));
        }
        const Json* kinds = library::builtin_bundle(library)->get("kinds");
        const Json* entry = kinds ? kinds->get(id) : nullptr;
        if (const Json* base = entry ? entry->get("base") : nullptr; base && base->is_string()) {
            art.outline = base->as_string();
        }
        return art;
    };
}

std::optional<std::string> Lowering::compartment_problem(const std::string& kind,
    const std::string& word, const std::optional<std::vector<std::string>>& names) const
{
    // A table's rows, and a row's parts, are elements inside it, not lines: whatever the kind
    // declares, a line there would not be drawn.
    if (const std::string_view drawn = table_base(kind); !drawn.empty()) {
        return no_compartment_message(
            kind, word, names ? *names : std::vector<std::string> { }, drawn);
    }
    if (!names || std::find(names->begin(), names->end(), word) != names->end()) {
        return std::nullopt;
    }
    return no_compartment_message(kind, word, *names);
}

void Lowering::kind_bases()
{
    const auto& kinds = result_.model.kinds;
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const KindDef& k = kinds[i];
        const auto& at = result_.source_map.kinds[i].base; // none for an imported kind
        if (!k.base || !at) {
            continue;
        }
        const std::string& base = *k.base;
        // A compartment its base already has is declared once, there.
        if (!k.compartments.empty()) {
            if (auto inherited = kind_compartments(base)) {
                for (const auto& c : k.compartments) {
                    if (std::find(inherited->begin(), inherited->end(), c) != inherited->end()) {
                        report(Severity::Warning, result_.source_map.kinds[i].name,
                            "Compartment \"" + c + "\" is already declared by \"" + base
                                + "\"; remove it here");
                    }
                }
            }
        }
        // `name "text"` is the fact where the kind has one of that name, so such a compartment
        // would never get a line.
        if (!k.compartments.empty()) {
            for (const auto& c : k.compartments) {
                if (find_fact_spec(element_known(k.name).specs, c)) {
                    report(Severity::Warning, result_.source_map.kinds[i].name,
                        "Compartment \"" + c + "\" is a fact of \"" + base + "\": `" + c
                            + " \"…\"` states that fact, so name the compartment otherwise");
                }
            }
        }
        // A table's rows are elements inside it, and a row is one line of it: neither draws a
        // compartment, so one declared there would be drawn over the table or lost.
        if (!k.compartments.empty()) {
            if (const std::string_view drawn = table_base(k.name); !drawn.empty()) {
                report(Severity::Warning, result_.source_map.kinds[i].name,
                    "A kind drawn as a " + std::string(drawn)
                        + " takes no compartment lines: " + table_parts(drawn));
            }
        }
        if (auto dot = base.find(':'); dot != std::string::npos) {
            if (!used_alias(base.substr(0, dot))) {
                report(Severity::Warning, *at, unimported_alias(base.substr(0, dot)));
            } else {
                check_library_kind(base, *at, k.name, /*declaration=*/true);
            }
            continue;
        }
        if (is_relationship_kind(kinds, k.name)) {
            if (k.shape && result_.source_map.kinds[i].shape) {
                report(Severity::Warning, *result_.source_map.kinds[i].shape,
                    "A relationship kind has no shape");
            }
            if (!k.compartments.empty()) {
                report(Severity::Warning, result_.source_map.kinds[i].name,
                    "A relationship kind has no compartments: a line draws none");
            }
            if (k.style.find("kindText")) {
                report(Severity::Warning, result_.source_map.kinds[i].name,
                    "kindText hides an element's kind text and does nothing on a line");
            }
            continue;
        }
        if (!find_kind(kinds, base)) {
            if (!is_builtin_kind(base)) {
                unknown_kinds_.emplace_back(*at, base);
            }
            continue;
        }
        // Walk the bases; coming back to this kind is a cycle (reported once, at each kind in it).
        const KindDef* step = &k;
        for (std::size_t n = 0; n <= kinds.size() && step && step->base; ++n) {
            step = find_kind(kinds, *step->base);
            if (step == &k) {
                report(Severity::Error, *at, "Kind \"" + k.name + "\" is a kind of itself");
                break;
            }
        }
    }
}

std::string Lowering::builtin_library_of(std::string_view dotted) const
{
    const auto& uses = result_.model.libraries;
    const auto dot = dotted.find(':');
    if (!uses || dot == std::string_view::npos) {
        return { };
    }
    const std::string_view alias = dotted.substr(0, dot);
    auto use = std::find_if(
        uses->begin(), uses->end(), [&](const LibraryUse& u) { return u.alias == alias; });
    if (use == uses->end() || !library::builtin_bundle(use->name)) {
        return { };
    }
    return use->name;
}

bool Lowering::names_relationship_kind(const std::string& kind) const
{
    if (kind == kAsyncKind || is_relationship_kind(result_.model.kinds, kind)) {
        return true;
    }
    const std::string root = relationship_kind_root(result_.model.kinds, kind);
    if (const auto dot = root.find(':'); dot != std::string::npos) {
        const std::string library = builtin_library_of(root);
        const std::string_view id = std::string_view(root).substr(dot + 1);
        return !library.empty() && library::builtin_relationship_kind_ids(library).contains(id)
            && !library::builtin_kind_ids(library).contains(id)
            && !library::builtin_shape_ids(library).contains(id);
    }
    return false;
}

void Lowering::check_library_kind(
    const std::string& kind, Span at, std::string_view element, bool declaration)
{
    // Worked out once per kind: a document has many elements of a few kinds.
    auto it = library_kinds_.find(kind);
    if (it == library_kinds_.end() || declaration) {
        std::optional<library::KindMiss> miss;
        if (const std::string library = builtin_library_of(kind); !library.empty()) {
            const auto dot = kind.find(':');
            const std::string_view id = std::string_view(kind).substr(dot + 1);
            if (!library::builtin_has_kind(library, id)) {
                miss = library::kind_miss(*library::builtin_bundle(library),
                    std::string_view(kind).substr(0, dot), id, declaration);
            }
        }
        if (declaration) { // rare, and what is said differs: not kept
            if (miss) {
                report(miss->error() ? Severity::Error : Severity::Warning, at,
                    miss->message(kind, { }, element));
            }
            return;
        }
        it = library_kinds_.emplace(kind, std::move(miss)).first;
    }
    if (const auto& miss = it->second) {
        report(miss->error() ? Severity::Error : Severity::Warning, at,
            miss->message(kind, element, { }));
    }
}

void Lowering::check_relationship_kind(const std::string& kind, Span at, bool selector)
{
    if (auto dot = kind.find(':'); dot != std::string::npos) {
        if (!used_alias(std::string_view(kind).substr(0, dot))) {
            report(Severity::Warning, at, unimported_alias(kind.substr(0, dot)));
            return;
        }
        // An arrow's library kind is the host's to check, with every library; a rule's in a
        // built-in library is checked here (and one on disk by the host as well).
        if (!selector) {
            return;
        }
        const std::string library = builtin_library_of(kind);
        if (library.empty()) {
            return;
        }
        const auto& ids = library::builtin_relationship_kind_ids(library);
        const std::string id = kind.substr(dot + 1);
        if (ids.contains(id)) {
            return;
        }
        // A line the library renamed (bpmn's `message` is `messageflow`).
        if (const Json* bundle = library::builtin_bundle(library)) {
            if (auto spelled = library::renamed_spelling(*bundle, true, id, kind.substr(0, dot))) {
                report(Severity::Error, at, "\"" + kind + "\" was renamed: write " + *spelled);
                return;
            }
        }
        if (library::builtin_kind_ids(library).contains(id)
            || library::builtin_shape_ids(library).contains(id)) {
            report(Severity::Warning, at,
                "\"" + kind + "\" is an element kind, not a relationship kind");
            return;
        }
        auto near = closest(id, ids);
        report(Severity::Warning, at,
            "Library \"" + library + "\" has no relationship kind \"" + id + "\""
                + (near ? "; did you mean " + kind.substr(0, dot + 1) + *near + "?" : ""));
        return;
    }
    if (const KindDef* def = find_kind(model().kinds, kind)) {
        if (is_relationship_kind(model().kinds, kind)) {
            return;
        }
        bool element = !declared_from_library(*def);
        // Built on a built-in library's element kind or shape that is not also its line. A base the
        // library lacks altogether is reported once, at the declaration.
        if (!element && selector) {
            const std::string root = relationship_kind_root(model().kinds, kind);
            const std::string library = builtin_library_of(root);
            const std::string_view id = std::string_view(root).substr(root.find(':') + 1);
            element = !library.empty()
                && !library::builtin_relationship_kind_ids(library).contains(id)
                && (library::builtin_kind_ids(library).contains(id)
                    || library::builtin_shape_ids(library).contains(id));
        }
        if (element) {
            report(Severity::Warning, at,
                "\"" + kind + "\" is an element kind, not a relationship kind");
        }
        return;
    }
    if (kind == kAsyncKind) {
        return;
    }
    if (is_builtin_kind(kind)) {
        report(
            Severity::Warning, at, "\"" + kind + "\" is an element kind, not a relationship kind");
        return;
    }
    std::vector<std::string> known { std::string(kAsyncKind) };
    for (const auto& k : model().kinds) {
        if (is_relationship_kind(model().kinds, k.name)) {
            known.push_back(k.name);
        }
    }
    auto near = closest(kind, known);
    report(Severity::Warning, at,
        "Unknown relationship kind \"" + kind + "\""
            + (near ? "; did you mean " + *near + "?" : ""));
}

bool Lowering::declared_from_library(const KindDef& def) const
{
    const auto& kinds = result_.model.kinds;
    const KindDef* step = &def;
    for (std::size_t n = 0; n <= kinds.size() && step && step->base; ++n) {
        if (step->base->find(':') != std::string::npos) {
            return true;
        }
        step = find_kind(kinds, *step->base);
    }
    return false;
}

} // namespace dd::dsl::lowering
