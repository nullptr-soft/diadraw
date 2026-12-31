// What a model names that its libraries do not have: unknown kinds, lines, themes, notations and
// facts, and the category sets and arcs drawn with a shape.

#include "diadraw/library/library.hpp"

#include "diadraw/library/builtin.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

#include "c4.hpp"
#include "diadraw/base/text.hpp"
#include "library_json.hpp"

namespace dd::library {

namespace {

    /// `category` or `arc` when `shape` is that base shape, else empty.
    std::string_view as_set(std::string_view shape)
    {
        return shape == "category" ? "category" : shape == "arc" ? "arc" : "";
    }

    /// The base shape each element is drawn as, where it is `category` or `arc`, as the renderer
    /// works it out: its own shape or a style block's, then its declared kinds', then its library
    /// kind's outline; a library shape by the base shape it is drawn on. Empty for any other. This
    /// runs on every check of a document that uses a library with sets (the er library), so what
    /// depends only on a kind or a shape is worked out once per kind or shape, and an element is
    /// copied only when a style block sets a shape.
    class SetShapes {
    public:
        /// The shapes of the elements of `model`. The model and the set must outlive this.
        SetShapes(const Model& model, const LibrarySet& set)
            : model_(model)
            , set_(set)
        {
            if (std::ranges::any_of(model.styles,
                    [](const StyleRule& r) { return r.style.find("shape") != nullptr; })) {
                // Style blocks reach library kinds through their lineage, as resolve_view matches
                // them.
                rules_.emplace(model.styles, model.kinds,
                    [&set](const std::string& kind) -> std::optional<std::string> {
                        const auto art = set.kind(kind);
                        return art ? art->base : std::nullopt;
                    });
            }
        }

        /// Whether the element is drawn as a set shape, `category` or `arc`, by its own shape, the
        /// style blocks and its kind. Empty text for any other shape, or when that is not known.
        std::string_view of(const Element& written)
        {
            // An own base shape is what it is drawn as: no style block or kind changes it.
            if (written.shape && written.shape->find(':') == std::string::npos) {
                return as_set(*written.shape);
            }
            if (rules_) {
                Element e = written;
                apply_rule_shape(*rules_, e); // a style block's shape, before the kind's
                return resolve(e);
            }
            if (written.shape) {
                return shape_base(*written.shape);
            }
            auto it = by_kind_.find(written.kind);
            if (it == by_kind_.end()) {
                Element e; // the kind alone decides
                e.kind = written.kind;
                it = by_kind_.emplace(written.kind, resolve(e)).first;
            }
            return it->second;
        }

    private:
        /// `e` after its style blocks: its declared kinds, then its library kind or shape.
        std::string_view resolve(Element& e)
        {
            apply_declared_kind(model_.kinds, e);
            if (e.shape) {
                return shape_base(*e.shape);
            }
            if (e.kind.find(':') == std::string::npos) {
                return "";
            }
            auto it = library_kinds_.find(e.kind);
            if (it == library_kinds_.end()) {
                std::string_view found;
                if (const auto art = set_.kind(e.kind)) {
                    found = art->outline ? as_set(*art->outline)
                        : art->shape     ? shape_base(*art->shape)
                                         : std::string_view { };
                }
                it = library_kinds_.emplace(e.kind, found).first;
            }
            return it->second;
        }

        /// A base shape's set shape, or a library shape's by the base shape it is drawn on. Empty
        /// for any other.
        std::string_view shape_base(const std::string& shape)
        {
            if (shape.find(':') == std::string::npos) {
                return as_set(shape);
            }
            auto it = library_shapes_.find(shape);
            if (it == library_shapes_.end()) {
                const auto art = set_.art(shape);
                it = library_shapes_
                         .emplace(shape, art && art->shape.base ? as_set(*art->shape.base) : "")
                         .first;
            }
            return it->second;
        }

        const Model& model_;
        const LibrarySet& set_;
        std::optional<RuleIndex> rules_;
        std::map<std::string, std::string_view, std::less<>> by_kind_, library_kinds_,
            library_shapes_;
    };

    /// What a category set or an exclusive arc cannot draw as written: an element in one, a line in
    /// a set that does not end on the element the set's lines share, an arc whose lines share no
    /// element or that has one line, and a line ending on an arc. Each is a warning, at the element
    /// or the line, with what to write instead.
    void set_problems(const Model& model, const LibrarySet& set, std::vector<UnknownReference>& out)
    {
        // Most documents have no set or arc: only when a shape (an element's, a declared kind's or
        // a style block's) says `category` or `arc`, or a library draws one, is each element's
        // shape worked out, as the renderer does.
        auto literal = [](const std::optional<std::string>& shape) {
            return shape && (*shape == "category" || *shape == "arc");
        };
        const bool any = set.draws_sets()
            || std::ranges::any_of(
                model.elements, [&](const Element& e) { return literal(e.shape); })
            || std::ranges::any_of(model.kinds, [&](const KindDef& k) { return literal(k.shape); })
            || std::ranges::any_of(model.styles, [&](const StyleRule& r) {
                   const std::string* shape = r.style.find("shape");
                   return shape && literal(*shape);
               });
        if (!any) {
            return;
        }
        std::map<std::string, std::string_view, std::less<>> sets; // id → "category" or "arc"
        SetShapes shapes(model, set);
        for (const auto& e : model.elements) {
            if (const std::string_view shape = shapes.of(e); !shape.empty()) {
                sets.emplace(e.id, shape);
            }
        }
        if (sets.empty()) {
            return;
        }
        auto what = [](std::string_view shape) {
            return shape == "category" ? std::string("a category set")
                                       : std::string("an exclusive arc");
        };
        auto warn = [&](const std::string& id, bool line, std::string note) {
            UnknownReference u { id, false, { }, { }, line };
            u.note = std::move(note);
            out.push_back(std::move(u));
        };
        for (const auto& e : model.elements) {
            for (const auto& g : e.member_of) {
                if (auto it = sets.find(g); it != sets.end()) {
                    warn(e.id, false,
                        "\"" + g + "\" is " + what(it->second)
                            + ", which holds lines, not elements: write `in " + g
                            + "` on a line of \"" + e.id + "\"");
                }
            }
        }
        // One with elements inside it is drawn as their container, not from its lines.
        std::set<std::string_view, std::less<>> containers;
        // A port sits on its owner's edge and does not make it a container (layout and the
        // renderer).
        std::optional<KindBaseResolver> bases; // only once an element is inside a set
        for (const auto& e : model.elements) {
            if (!e.parent || !sets.count(*e.parent)) {
                continue;
            }
            if (!bases) {
                bases = set.kind_bases();
            }
            if (!is_port_kind(model.kinds, e.kind, *bases)) {
                containers.insert(*e.parent);
            }
        }
        for (const auto& id : containers) {
            warn(std::string(id), false,
                "\"" + std::string(id) + "\" is " + what(sets.find(id)->second)
                    + " with elements inside it, so it is drawn as their container, not from its "
                      "lines: move them out of "
                      "it, or give it another shape");
        }
        std::map<std::string, std::vector<const Relationship*>, std::less<>> lines;
        for (const auto& r : model.relationships) {
            for (const auto& g : r.member_of) {
                auto it = sets.find(g);
                if (it == sets.end()) {
                    continue;
                }
                if (r.line_in(g)) {
                    lines[g].push_back(&r);
                } else if (it->second
                    == "category") { // a line ending on an arc is warned about below
                    warn(r.id, true,
                        "This line ends on \"" + g + "\", a category set it is in: take `in " + g
                            + "` off it; the set draws its stem itself");
                }
            }
            for (const ElementId* end : { &r.source.element, &r.target.element }) {
                if (auto it = sets.find(*end); it != sets.end() && it->second == "arc") {
                    warn(r.id, true,
                        "\"" + *end
                            + "\" is an exclusive arc, which is drawn across lines: a line cannot "
                              "end on it");
                }
            }
        }
        for (const auto& [id, shape] : sets) {
            if (containers.count(id)) {
                continue;
            }
            const auto it = lines.find(id);
            const std::vector<const Relationship*> none;
            const auto& members = it == lines.end() ? none : it->second;
            if (shape == "category") {
                const auto end = shared_end(members);
                if (!end) {
                    warn(id, false,
                        "A category set is drawn from its lines, so it is drawn alone: write `in "
                            + id + "` on the lines between its supertype and its subtypes");
                    continue;
                }
                for (const Relationship* r : members) {
                    if ((end->target ? r->target.element : r->source.element) != end->element) {
                        warn(r->id, true,
                            "The lines in category set \"" + id + "\" share their "
                                + (end->target ? "target" : "source") + " \"" + end->element
                                + "\", and this one does not end on it, so it is drawn apart from "
                                  "the set: make it end on \""
                                + end->element + "\", or put it in another set");
                    }
                }
                continue;
            }
            if (members.size() < 2) {
                warn(id, false,
                    "An exclusive arc is drawn across two lines or more: write `in " + id
                        + "` on its lines");
                continue;
            }
            if (!common_end(members)) {
                warn(id, false,
                    "The lines in exclusive arc \"" + id
                        + "\" share no element, so it is not drawn: an arc's lines all end on one");
            }
        }
    }

} // namespace

std::string KindMiss::message(
    std::string_view ref, std::string_view element, std::string_view declared) const
{
    const std::string quoted = "\"" + std::string(ref) + "\"";
    switch (why) {
    case Why::Renamed:
        return quoted + " was renamed: write " + now;
    case Why::Relationship:
        return quoted + " is a relationship kind: write it in an arrow, as a -[" + std::string(ref)
            + "]-> b";
    case Why::Shape:
        return quoted + " is a shape, not a kind: "
            + (element.empty() ? "build `kind " + std::string(declared)
                        + " = <the kind it draws> { shape " + std::string(ref) + " }`"
                               : "write the kind it draws, and `style " + std::string(element)
                        + " { shape " + std::string(ref) + " }`");
    case Why::Unknown:
        break;
    }
    return "No kind " + quoted + " in its library"
        + (now.empty() ? "" : "; did you mean " + now + "?");
}

std::optional<KindMiss> kind_miss(
    const Json& lib, std::string_view alias, std::string_view id, bool declared)
{
    auto entry = [&](const char* section) -> const Json* {
        const Json* all = lib.get(section);
        const Json* e = all && all->is_object() ? all->get(id) : nullptr;
        return js_truthy(e) ? e : nullptr;
    };
    // As LibrarySet::has_kind reads it: a kind, or a shape that names the kind it draws.
    if (const Json* k = entry("kinds"); k && k->is_object()) {
        return std::nullopt;
    }
    if (const Json* s = entry("shapes"); s && s->is_object() && js_truthy(s->get("kind"))) {
        return std::nullopt;
    }
    const bool relationship = entry("relationships") != nullptr;
    if (declared && relationship) {
        return std::nullopt; // a kind of the library's line
    }
    KindMiss miss;
    if (auto now = declared ? renamed_kind_only(lib, id, alias, "a kind declaration")
                            : renamed_spelling(lib, false, id, alias)) {
        miss.why = KindMiss::Why::Renamed;
        miss.now = std::move(*now);
    } else if (relationship) {
        miss.why = KindMiss::Why::Relationship;
    } else if (entry("shapes") || entry("composites") || js_truthy(lib.get("open"))) {
        // As LibrarySet::has reads a look: a shape, a composite, or any name of an open library.
        miss.why = KindMiss::Why::Shape;
    } else if (const Json* kinds = lib.get("kinds"); kinds && kinds->is_object()) {
        // Not one that is only built on (bpmn's `event`): it is no kind to write.
        std::vector<std::string_view> ids;
        ids.reserve(kinds->as_object().size());
        for (const auto& [kind_id, kind] : kinds->as_object()) {
            if (!kind.is_object() || !js_truthy(kind.get("abstract"))) {
                ids.emplace_back(kind_id);
            }
        }
        if (auto near = closest(id, ids)) {
            miss.now = std::string(alias) + ':' + *near;
        }
    }
    return miss;
}

std::vector<UnknownReference> LibraryCheck::unknown_references() const
{
    std::vector<UnknownReference> out;
    auto in_used_library = [&](const std::string& ref) {
        auto dot = ref.find(':');
        return dot != std::string::npos && set_.library(std::string_view(ref).substr(0, dot));
    };
    // An old spelling the library renamed is an error that shows the new one.
    // A style selector or a `kind` declaration names a kind and takes no facts, so it is shown the
    // kind alone.
    auto with_rename = [&](UnknownReference u) {
        const auto dot = u.ref.find(':');
        const Json* lib = dot == std::string::npos
            ? nullptr
            : set_.library(std::string_view(u.ref).substr(0, dot));
        if (!lib) {
            return u;
        }
        const std::string_view alias = std::string_view(u.ref).substr(0, dot),
                               id = std::string_view(u.ref).substr(dot + 1);
        std::optional<std::string> now;
        if (u.relationship || (!u.style_rule && u.declared_kind.empty())) {
            now = set_.renamed(u.ref, u.relationship);
            if (now && !u.kind && !u.relationship) {
                *now += " as the element's kind";
            }
        } else if (u.style_rule) {
            now = renamed_kind_only(*lib, id, alias, "a style rule", true);
        } else if (u.kind) {
            now = renamed_kind_only(*lib, id, alias, "a kind declaration");
        } else if ((now = set_.renamed(u.ref, false, true))) {
            // A declared kind's shape: the kind is what it is built on, and takes no facts either.
            const auto full = set_.renamed(u.ref);
            const bool loses_facts = full && *full != *now;
            *now = "the kind as its base: kind " + u.declared_kind + " = " + *now + " { … }";
            if (loses_facts) {
                *now
                    += "; a kind declaration takes no facts: its elements are now written " + *full;
            }
        }
        if (now) {
            u.error = true;
            u.note = "\"" + u.ref + "\" was renamed: write " + *now;
        }
        return u;
    };
    // Kinds checked, by the kind: as elements' kinds, then as `kind` declarations' bases.
    std::array<std::map<std::string, std::optional<KindMiss>, std::less<>>, 2> misses;
    auto check = [&](const std::string& element, const std::string& declared,
                     const std::string& ref, bool kind) {
        if (!in_used_library(ref)) {
            return;
        }
        if (kind ? set_.has_kind(ref) : set_.has(ref)) {
            // A kind that is only built on, such as `bpmn:event`.
            if (std::optional<KindArt> k = kind ? set_.kind(ref) : std::nullopt;
                k && k->abstract && declared.empty()) {
                UnknownReference u { element, true, ref, declared };
                u.error = true;
                u.note = "\"" + ref + "\" is what other kinds are built on; write one of them";
                const auto built = set_.kinds_built_on(ref);
                for (std::size_t i = 0; i < built.size(); ++i) {
                    u.note += (i == 0 ? ": " : i + 1 == built.size() ? " or " : ", ") + built[i];
                }
                out.push_back(std::move(u));
            }
            return;
        }
        if (kind) {
            // Said as lowering says it of a built-in library's kind (an old name, a line's kind, a
            // look, or the closest kind). Worked out once per kind: a misspelt kind is usually on
            // many elements.
            auto& checked = misses[declared.empty() ? 0 : 1];
            auto it = checked.find(ref);
            if (it == checked.end()) {
                const auto dot = ref.find(':');
                const std::string_view alias = std::string_view(ref).substr(0, dot);
                const Json* lib = set_.library(alias);
                it = checked
                         .emplace(ref,
                             lib ? kind_miss(*lib, alias, std::string_view(ref).substr(dot + 1),
                                       !declared.empty())
                                 : std::nullopt)
                         .first;
            }
            const auto& miss = it->second;
            if (!miss) {
                return;
            }
            UnknownReference u { element, true, ref, declared };
            u.error = miss->error();
            u.note = miss->message(ref, element, declared);
            out.push_back(std::move(u));
            return;
        }
        UnknownReference u = with_rename({ element, kind, ref, declared });
        // A `shape` naming what is a kind now (bpmn's `task`, once a shape too).
        if (!u.error && set_.has_kind(ref)) {
            u.note = "\"" + ref + "\" is a kind, not a shape: write it as the element's kind";
        }
        out.push_back(std::move(u));
    };
    for (const auto& k : model_.kinds) {
        // A declared kind may be a kind of a library's element kind or of its relationship kind.
        if (k.base && !set_.has_relationship_kind(*k.base)) {
            check({ }, k.name, *k.base, true);
        }
        if (k.shape) {
            check({ }, k.name, *k.shape, false);
        }
    }
    // A kind whose elements sit on another element needs `on`, and an element of another kind
    // built on the same base that does sit on one is of that kind: `bpmn:catch … on review` is a
    // `bpmn:boundary`.
    auto check_on = [&](const Element& e) {
        if (!in_used_library(e.kind) || !set_.has_kind(e.kind)) {
            return;
        }
        const std::optional<KindArt> k = set_.kind(e.kind);
        if (!k || k->abstract || k->sits_on == e.on.has_value()) {
            return;
        }
        UnknownReference u { e.id, true, e.kind, { } };
        if (k->sits_on) {
            u.note = "A " + e.kind + " sits on another element: write `on` and the element's name";
        } else {
            if (!k->base) {
                return;
            }
            for (const auto& sibling : set_.kinds_built_on(*k->base)) {
                if (std::optional<KindArt> s = set_.kind(sibling); s && s->sits_on) {
                    u.note = "A " + e.kind + " on another element is a " + sibling + ": write "
                        + sibling;
                    break;
                }
            }
            if (u.note.empty()) {
                return;
            }
        }
        out.push_back(std::move(u));
    };
    // A kind's compartments, once per kind: only kinds of a library on disk are looked up.
    // Each kind's compartments, and whether it is drawn as a table or a row, worked out once.
    struct KindLines {
        std::optional<std::vector<std::string>> names;
        std::string_view drawn;
    };
    std::map<std::string, KindLines, std::less<>> compartments_of;
    const KindResolver library_kinds = [this](const std::string& ref) { return set_.kind(ref); };
    for (const auto& e : model_.elements) {
        check(e.id, { }, e.kind, true);
        check_on(e);
        const std::string root = relationship_kind_root(model_.kinds, e.kind);
        // A line in a compartment the kind lacks, of a library on disk: the core checks the
        // built-in libraries' kinds and drops those lines, and keeps the lines of kinds it does not
        // know.
        if (!e.compartments.empty()) {
            auto it = compartments_of.find(e.kind);
            if (it == compartments_of.end()) {
                std::optional<std::vector<std::string>> names;
                const auto dot = root.find(':');
                const ResolvedLibrary* lib = nullptr;
                if (dot != std::string::npos) {
                    for (const auto& l : set_.libraries()) {
                        if (l.use.alias == std::string_view(root).substr(0, dot)) {
                            lib = &l;
                        }
                    }
                }
                if (lib && !builtin_bundle(lib->use.name) && set_.has_kind(root)) {
                    names = kind_compartments(model_.kinds, e.kind, library_kinds);
                }
                const std::string_view drawn = names
                    ? table_drawn(model_.kinds, e.kind, library_kinds)
                    : std::string_view { };
                it = compartments_of.emplace(e.kind, KindLines { std::move(names), drawn }).first;
            }
            if (const auto& [names, drawn] = it->second; names) {
                for (const auto& c : e.compartments) {
                    if (!drawn.empty()
                        || std::find(names->begin(), names->end(), c.name) == names->end()) {
                        UnknownReference u { e.id, true, root, { } };
                        u.note = no_compartment_message(e.kind, c.name, *names, drawn);
                        u.error = true; // as the text reports it for a built-in library's kind
                        out.push_back(std::move(u));
                    }
                }
            }
        }
        // A declared kind standing for a library's relationship kind is no element kind.
        if (root != e.kind && set_.has_relationship_kind(root)) {
            out.push_back({ e.id, true, root, { } });
        }
        if (e.shape) {
            check(e.id, { }, *e.shape, false);
        }
    }
    for (const auto& r : model_.relationships) {
        if (!r.kind) {
            continue;
        }
        // A declared kind's root is the library kind it stands for (`kind weak = uml:aggregates
        // {}`).
        std::string root = relationship_kind_root(model_.kinds, *r.kind);
        if (!in_used_library(root)) {
            continue;
        }
        if (set_.has_relationship_kind(root)) {
            // A kind whose direction is a fact says it with that fact, not with `<-`.
            if (auto spelled = r.bidirectional ? set_.two_way(root) : std::nullopt) {
                UnknownReference u { r.id, false, root, { }, true };
                u.note = "A " + root + " to both ends is written `-[" + *r.kind + "]-> … "
                    + *spelled + "`, not with `<-`";
                out.push_back(std::move(u));
            }
            continue;
        }
        // A declared kind's base the library lacks altogether is reported once, at the declaration.
        if (root != *r.kind && !set_.has_kind(root)) {
            continue;
        }
        out.push_back(with_rename({ r.id, false, root, { }, true }));
    }
    set_problems(model_, set_, out);
    c4_problems(model_, set_, out);
    // The kind a style rule names, in a library on disk: the core checks the built-in libraries'
    // with what it knows of them, and reports these the same way.
    auto on_disk = [&](const std::string& ref) {
        const auto alias = std::string_view(ref).substr(0, ref.find(':'));
        for (const auto& l : set_.libraries()) {
            if (l.use.alias == alias) {
                return !builtin_bundle(l.use.name);
            }
        }
        return false;
    };
    // `theme` is the index in `model.themes` of the theme whose rule this is.
    auto check_rule = [&](const StyleRule& rule, std::size_t i, std::optional<std::size_t> theme) {
        if (!rule.kind) {
            return;
        }
        const std::string root = relationship_kind_root(model_.kinds, *rule.kind);
        if (!in_used_library(root)) {
            return;
        }
        auto add = [&](UnknownReference u) {
            if (theme) {
                u.theme = theme;
                u.theme_name = model_.themes[*theme].name;
            }
            out.push_back(std::move(u));
        };
        if (rule.target == StyleTarget::Elements && !set_.has_relationship_kind(root)) {
            // A kind the library lacks styles nothing; the core cannot tell, not knowing the
            // library. A shape that was a kind once (`c4:container`) is reported with its new
            // spelling.
            if (root == *rule.kind && !set_.has_kind(root)
                && (!set_.has(root) || set_.renamed(root))) {
                UnknownReference u { *rule.kind, true, root, { }, false, i };
                const std::string alias = root.substr(0, root.find(':') + 1);
                // The library's kinds, and its shapes that say a kind, which work as kinds.
                std::vector<std::string> ids;
                if (const Json* lib
                    = set_.library(std::string_view(alias).substr(0, alias.size() - 1))) {
                    for (const auto& [id, _] : members(lib->get("kinds"))) {
                        ids.push_back(id);
                    }
                    for (const auto& [id, shape] : members(lib->get("shapes"))) {
                        if (shape.is_object() && js_truthy(shape.get("kind"))) {
                            ids.push_back(id);
                        }
                    }
                }
                if (auto near = closest(std::string_view(root).substr(alias.size()), ids)) {
                    u.note = "No kind \"" + root + "\" in its library; did you mean " + alias
                        + *near + "?";
                }
                add(with_rename(std::move(u)));
            }
            return;
        }
        if (!on_disk(root)) {
            return;
        }
        if (rule.target == StyleTarget::Relationships) {
            if (set_.has_relationship_kind(root)) {
                return;
            }
            // A declared kind's base the library lacks altogether is reported once, at the
            // declaration.
            if (root != *rule.kind && !set_.has_kind(root) && !set_.has(root)) {
                return;
            }
            UnknownReference u { "relationship " + *rule.kind, true, root, { }, true, i };
            if (set_.has_kind(root) || set_.has(root)) {
                u.note = "\"" + *rule.kind + "\" is an element kind, not a relationship kind";
            } else {
                // The closest of the library's own lines, as the core suggests for a built-in
                // library.
                const std::string alias = root.substr(0, root.find(':') + 1);
                std::vector<std::string> ids;
                for (const auto& [ref, label] : set_.relationship_kinds()) {
                    if (ref.starts_with(alias)) {
                        ids.push_back(ref.substr(alias.size()));
                    }
                }
                if (auto near = closest(std::string_view(root).substr(alias.size()), ids)) {
                    u.note = "No relationship kind \"" + root + "\" in its library; did you mean "
                        + alias + *near + "?";
                }
            }
            add(std::move(u));
        } else if (!set_.has_kind(root) && !set_.has(root)) {
            UnknownReference u { *rule.kind, true, root, { }, true, i };
            u.error = true;
            u.note = "A rule for a relationship kind starts with `relationship`: write `style "
                     "relationship "
                + *rule.kind + " { … }`";
            add(std::move(u));
        }
    };
    for (std::size_t i = 0; i < model_.styles.size(); ++i) {
        check_rule(model_.styles[i], i, std::nullopt);
    }
    for (std::size_t t = 0; t < model_.themes.size(); ++t) {
        for (std::size_t i = 0; i < model_.themes[t].rules.size(); ++i) {
            check_rule(model_.themes[t].rules[i], i, t);
        }
    }
    // A shape a style block draws (`style shop.db { shape c4:database }`).
    for (std::size_t i = 0; i < model_.styles.size(); ++i) {
        const std::string* shape = model_.styles[i].style.find("shape");
        if (!shape || !in_used_library(*shape) || set_.has(*shape)) {
            continue;
        }
        UnknownReference u { model_.styles[i].kind.value_or(""), false, *shape, { }, false, i };
        if (const auto now = set_.renamed(*shape)) {
            // An old shape-kind is a kind now: the elements take it, with its facts.
            u.error = true;
            u.note = "\"" + *shape
                + "\" was renamed, and is a kind, not a shape: write its elements as " + *now;
        } else if (set_.has_kind(*shape)) {
            u.note = "\"" + *shape + "\" is a kind, not a shape: give the elements that kind";
        }
        out.push_back(std::move(u));
    }
    return out;
}

} // namespace dd::library
