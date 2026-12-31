// The facts a library's kinds and lines take: their specs, the problems of a model's facts with
// them, and the compartments a manifest's kind declares.

#include "diadraw/library/library.hpp"

#include "diadraw/library/builtin.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "c4.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "library_json.hpp"

namespace dd::library {

// ── kind facts ─────────────────────────────────────────────────────────────────────────────────

namespace {

    /// `alias:id` split at its first colon; nullopt without one.
    std::optional<std::pair<std::string_view, std::string_view>> split_ref(std::string_view ref)
    {
        auto dot = ref.find(':');
        if (dot == std::string_view::npos || dot == 0 || dot + 1 == ref.size()) {
            return std::nullopt;
        }
        return std::pair { ref.substr(0, dot), ref.substr(dot + 1) };
    }

    /// `specs` with those of `more` whose names it does not have yet.
    void add_specs(std::vector<FactSpec>& specs, std::vector<FactSpec> more)
    {
        for (auto& spec : more) {
            if (!find_fact_spec(specs, spec.name)) {
                specs.push_back(std::move(spec));
            }
        }
    }

    /// The facts of the library relationship kind `alias:id`.
    std::vector<FactSpec> relationship_entry_facts(
        const LibraryLookup& library, std::string_view ref)
    {
        auto parts = split_ref(ref);
        if (!parts || !library) {
            return { };
        }
        const Json* lib = library(parts->first);
        const Json* entries = lib ? lib->get("relationships") : nullptr;
        const Json* entry = entries && entries->is_object() ? entries->get(parts->second) : nullptr;
        return entry && entry->is_object() ? read_fact_specs(entry->get("facts"))
                                           : std::vector<FactSpec> { };
    }

    /// The facts of the library kind `alias:id`: those of the kind of that name, or without one
    /// those of the shape that says which kind it draws (`team:store`). A kind wins over a shape of
    /// its name, and a shape with no `kind` is no kind, as LibrarySet::kind_base and
    /// manifest_kind_compartments read the reference: `lib build` warns at the facts of a shape
    /// that is not a kind.
    std::vector<FactSpec> kind_entry_facts(const LibraryLookup& library, std::string_view ref)
    {
        auto parts = split_ref(ref);
        if (!parts || !library) {
            return { };
        }
        const Json* lib = library(parts->first);
        if (!lib) {
            return { };
        }
        const Json* kinds = lib->get("kinds");
        if (const Json* k = kinds && kinds->is_object() ? kinds->get(parts->second) : nullptr;
            k && k->is_object()) {
            return read_fact_specs(k->get("facts"));
        }
        const Json* shapes = lib->get("shapes");
        const Json* shape = shapes && shapes->is_object() ? shapes->get(parts->second) : nullptr;
        if (!shape || !shape->is_object() || !js_truthy(shape->get("kind"))) {
            return { };
        }
        return read_fact_specs(shape->get("facts"));
    }

    /// The first library kind in a lineage whose library `library` finds: its alias, or empty.
    std::string_view library_alias(
        std::span<const std::string> lineage, const LibraryLookup& library)
    {
        for (const auto& kind : lineage) {
            if (auto parts = split_ref(kind); parts && library && library(parts->first)) {
                return parts->first;
            }
        }
        return { };
    }

    /// The library alias of the first library kind in a lineage, found or not; empty when none.
    std::string_view any_library_alias(std::span<const std::string> lineage)
    {
        for (const auto& kind : lineage) {
            if (auto parts = split_ref(kind)) {
                return parts->first;
            }
        }
        return { };
    }

} // namespace

std::string quote_list(const std::vector<std::string>& words)
{
    std::string out;
    for (std::size_t i = 0; i < words.size(); ++i) {
        if (i) {
            out += i + 1 == words.size() ? " or " : ", ";
        }
        out += words[i];
    }
    return out;
}

std::vector<FactSpec> read_fact_specs(const Json* facts)
{
    std::vector<FactSpec> out;
    if (!facts || !facts->is_object()) {
        return out;
    }
    for (const auto& [name, f] : members(facts)) {
        if (!f.is_object() || !is_name(name) || is_reserved_fact_name(name)) {
            continue;
        }
        FactSpec spec;
        spec.name = name;
        const Json* values = f.get("values");
        if (values && values->is_array()) {
            spec.type = FactType::Values;
            for (const auto& v : values->as_array()) {
                if (const std::string* w = string_of(&v); w && is_name(*w)) {
                    spec.values.push_back(*w);
                }
            }
            if (spec.values.empty()) {
                continue;
            }
        } else if (const std::string* t = string_of(f.get("type"))) {
            if (*t == "bool") {
                spec.type = FactType::Bool;
            } else if (*t == "text") {
                spec.type = FactType::Text;
            } else if (*t == "element") {
                spec.type = FactType::Element;
            } else if (*t == "elements") {
                spec.type = FactType::Elements;
            } else {
                continue;
            }
        } else {
            continue;
        }
        if (const Json* d = f.get("default")) {
            if (d->is_bool() && spec.type == FactType::Bool) {
                spec.default_value = d->as_bool() ? "true" : "false";
            } else if (const std::string* text = string_of(d); text && spec.type != FactType::Bool
                && spec.type != FactType::Element && spec.type != FactType::Elements) {
                if (spec.type != FactType::Values
                    || std::find(spec.values.begin(), spec.values.end(), *text)
                        != spec.values.end()) {
                    spec.default_value = *text;
                }
            }
        }
        if (const std::string* d = string_of(f.get("description"))) {
            spec.description = *d;
        }
        out.push_back(std::move(spec));
    }
    return out;
}

std::string look_message(std::string_view owner, bool relationship, std::string_view entry)
{
    // A key of the other item's list only: following the usual advice would style nothing.
    const std::string key(entry.substr(0, entry.find(' ')));
    const auto& own = relationship ? relationship_style_keys() : element_style_keys();
    if (std::ranges::find(own, key) == own.end()) {
        return "\"" + key + "\" is " + (relationship ? "an element's" : "a line's")
            + " look, not a clause: it goes in a style rule for "
            + (relationship ? "an element" : "a line");
    }
    if (relationship) {
        return "A line's look goes in a style rule: name the line (`name = a -> b`) and write "
               "style name { "
            + std::string(entry) + " }";
    }
    return "An element's look goes in a style rule that names it: write style " + std::string(owner)
        + " { " + std::string(entry) + " }";
}

bool is_reserved_fact_name(std::string_view name)
{
    return is_clause_keyword(name) || is_style_key(name);
}

bool is_style_key(std::string_view name)
{
    const auto& element = element_style_keys();
    const auto& line = relationship_style_keys();
    return std::ranges::find(element, name) != element.end()
        || std::ranges::find(line, name) != line.end();
}

std::vector<std::string> fact_words(const FactSpec& spec)
{
    if (spec.type == FactType::Values) {
        return spec.values;
    }
    if (spec.type == FactType::Bool) {
        return { "true", "false" };
    }
    return { };
}

std::vector<FactSpec> element_fact_specs(const std::vector<KindDef>& kinds, std::string_view kind,
    const LibraryLookup& library, const KindBaseResolver& bases)
{
    std::vector<FactSpec> out;
    for (const auto& k : kind_lineage(kinds, kind, bases)) {
        add_specs(out, kind_entry_facts(library, k));
    }
    return out;
}

std::vector<FactSpec> relationship_fact_specs(const Model& model, const Relationship& relationship,
    const LibraryLookup& library, const KindBaseResolver& bases)
{
    if (relationship.kind) {
        const std::string root = relationship_kind_root(model.kinds, *relationship.kind);
        return relationship_entry_facts(library, root);
    }
    const Element* source = model.elements.find(relationship.source.element);
    if (!source) {
        return { };
    }
    return plain_line_fact_specs(kind_lineage(model.kinds, source->written_kind(), bases), library);
}

std::vector<FactSpec> plain_line_fact_specs(
    std::span<const std::string> source_lineage, const LibraryLookup& library)
{
    if (!library) {
        return { };
    }
    std::string_view alias = library_alias(source_lineage, library);
    if (alias.empty()) {
        return { };
    }
    const Json* plain = library(alias)->get("plainRelationship");
    return plain && plain->is_object() ? read_fact_specs(plain->get("facts"))
                                       : std::vector<FactSpec> { };
}

namespace {

    /// Checks items' facts against what their kinds declare, remembering per kind what does not
    /// depend on the item: a BPMN document has many items of a few kinds.
    class FactChecker {
    public:
        /// What to check with, all of which must outlive this. The problems are added to `out`.
        FactChecker(const Model& model, const LibraryLookup& library, const KindBaseResolver& bases,
            const std::function<bool(std::string_view alias)>& skip, std::vector<FactProblem>& out)
            : model_(model)
            , library_(library)
            , bases_(bases)
            , skip_(skip)
            , out_(out)
        {
        }

        /// Reports facts named like style keys too, which lowering otherwise reports: for an edit
        /// that is not in the text yet.
        FactChecker& reporting_looks()
        {
            looks_ = true;
            return *this;
        }

        /// Values the caller has reported as quoted otherwise than the kind takes.
        void misquoted(const MisquotedValue& m) { misquoted_ = &m; }

        /// Checks the facts of an element against those its kind declares.
        void element(const Element& e)
        {
            if (e.facts.empty()) {
                return;
            }
            const Entry& entry = element_entry(e.written_kind());
            if (entry.checked) {
                check(e.id, false, e.facts, entry, e.parent);
            } else if (looks_) {
                check_looks(e.id, false, e.facts);
            }
        }

        /// Checks the facts of a line against those its kind declares, or for a plain line, those
        /// its source's library does.
        void relationship(const Relationship& r)
        {
            if (r.facts.empty()) {
                return;
            }
            const Element* source = model_.elements.find(r.source.element);
            const Entry* entry = nullptr;
            if (r.kind) {
                entry = &relationship_entry(*r.kind);
            } else {
                entry = &plain_entry(source ? source->written_kind() : std::string());
            }
            if (entry->checked) {
                check(r.id, true, r.facts, *entry, source ? source->parent : std::nullopt);
            } else if (looks_) {
                check_looks(r.id, true, r.facts);
            }
        }

    private:
        struct Entry {
            bool checked = false;
            std::vector<FactSpec> specs;
            std::string what; // names the item's kind in messages
            std::string note; // after an unknown fact's message
        };

        /// Whether to check an item whose kind's lineage is `lineage`: one from a library `library`
        /// finds and `skip` does not skip, or, without `skip`, one from no library at all.
        bool checked(std::span<const std::string> lineage) const
        {
            std::string_view any = any_library_alias(lineage);
            if (any.empty()) {
                return !skip_;
            }
            if (!library_ || !library_(any)) {
                return false;
            }
            return !(skip_ && skip_(any));
        }

        /// What to check the elements of a kind against, worked out once for each kind.
        const Entry& element_entry(const std::string& kind)
        {
            auto it = elements_.find(kind);
            if (it != elements_.end()) {
                return it->second;
            }
            Entry e;
            e.checked = checked(kind_lineage(model_.kinds, kind, bases_));
            if (e.checked) {
                e.specs = element_fact_specs(model_.kinds, kind, library_, bases_);
            }
            e.what = "Kind " + kind;
            return elements_.emplace(kind, std::move(e)).first->second;
        }

        /// The same for the lines of a kind.
        const Entry& relationship_entry(const std::string& kind)
        {
            auto it = relationships_.find(kind);
            if (it != relationships_.end()) {
                return it->second;
            }
            Entry e;
            const std::string root = relationship_kind_root(model_.kinds, kind);
            const std::string lineage[] = { root };
            e.checked = checked(lineage);
            if (e.checked) {
                e.specs = relationship_entry_facts(library_, root);
            }
            e.what = kind == kAsyncKind ? "An async line (->>)" : "Relationship kind " + kind;
            return relationships_.emplace(kind, std::move(e)).first->second;
        }

        /// A plain line takes the `plainRelationship` facts of its source's library.
        const Entry& plain_entry(const std::string& source_kind)
        {
            auto it = plain_.find(source_kind);
            if (it != plain_.end()) {
                return it->second;
            }
            Entry e;
            const auto lineage = source_kind.empty()
                ? std::vector<std::string> { }
                : kind_lineage(model_.kinds, source_kind, bases_);
            e.checked = checked(lineage);
            if (e.checked) {
                e.specs = plain_line_fact_specs(lineage, library_);
            }
            e.what = "A plain line from "
                + (source_kind.empty() ? std::string("an element") : source_kind);
            e.note = "; a plain line takes the facts of its source's library";
            return plain_.emplace(source_kind, std::move(e)).first->second;
        }

        /// Checks an item's facts one by one against its kind's: the names, the number of values
        /// and the values.
        void check(const std::string& owner, bool relationship, const Facts& facts,
            const Entry& entry, const std::optional<ElementId>& scope)
        {
            const std::vector<FactSpec>& specs = entry.specs;
            for (std::size_t i = 0; i < facts.size(); ++i) {
                const Fact& f = facts[i];
                auto add = [&](std::optional<std::size_t> value, bool error, std::string message,
                               bool statement = false) {
                    out_.push_back({ owner, relationship, i, value, error, statement,
                        std::move(message), std::nullopt });
                };
                // A look written as a clause: lowering reports it as one, and no fact can have its
                // name.
                if (is_style_key(f.name)) {
                    if (looks_) {
                        add(std::nullopt, true, fact_look_message(owner, relationship, f));
                    }
                    continue;
                }
                const FactSpec* spec = find_fact_spec(specs, f.name);
                if (!spec) {
                    std::vector<std::string> names;
                    for (const auto& s : specs) {
                        names.push_back(s.name);
                    }
                    std::string message = entry.what + " has no fact \"" + f.name + "\"";
                    auto near = closest(f.name, names);
                    if (near) {
                        message += "; did you mean " + *near + "?";
                    }
                    message += names.empty() ? std::string(": it declares none")
                                             : "; its facts are " + quote_list(names);
                    add(std::nullopt, false, message + entry.note, !near);
                    continue;
                }
                // The last value the kind takes counts, as for every clause written twice.
                std::optional<std::size_t> last_taken;
                for (std::size_t v = 0; v < f.values.size(); ++v) {
                    const std::string& value = f.values[v];
                    if (misquoted_ && *misquoted_
                        && (*misquoted_)(owner, relationship, f.name, v)) {
                        continue; // not taken
                    }
                    const std::size_t problems = out_.size();
                    switch (spec->type) {
                    case FactType::Values:
                    case FactType::Bool: {
                        const bool word = f.value_kind == FactValueKind::Word;
                        if (word
                            && (spec->type == FactType::Bool
                                    ? value == "true" || value == "false"
                                    : std::ranges::find(spec->values, value)
                                        != spec->values.end())) {
                            break;
                        }
                        auto words = fact_words(*spec);
                        std::string message = "\"" + f.name + "\" is " + quote_list(words)
                            + ", not "
                            + (f.value_kind == FactValueKind::Text ? "\"" + value + "\"" : value);
                        if (word) {
                            if (auto near = closest(value, words)) {
                                message += "; did you mean " + *near + "?";
                            }
                        }
                        add(v, false, std::move(message));
                        break;
                    }
                    case FactType::Text:
                        if (f.value_kind != FactValueKind::Text) {
                            add(v, false,
                                "\"" + f.name + "\" is a text in quotes: " + f.name + " \"" + value
                                    + "\"");
                        }
                        break;
                    case FactType::Element:
                    case FactType::Elements: {
                        if (f.value_kind == FactValueKind::Text) {
                            add(v, false,
                                "\"" + f.name + "\" names an element, not a text: " + f.name + " "
                                    + value);
                            break;
                        }
                        // An element value is a full id once resolved; a word from a library the
                        // core did not know is looked up from the item's scope outwards, as names
                        // are.
                        bool found = model_.elements.contains(value);
                        for (std::string at = scope.value_or(""); !found && !at.empty();) {
                            found = model_.elements.contains(at + "." + value);
                            auto dot = at.rfind('.');
                            at = dot == std::string::npos ? std::string() : at.substr(0, dot);
                        }
                        if (!found) {
                            add(v, true, "No element \"" + value + "\" for \"" + f.name + "\"");
                        }
                        break;
                    }
                    }
                    if (out_.size() == problems) {
                        last_taken = v;
                    }
                }
                if (spec->type == FactType::Elements || f.values.size() < 2) {
                    continue;
                }
                const std::size_t counted = last_taken.value_or(f.values.size() - 1);
                const std::string which = counted + 1 == f.values.size()
                    ? "the last one counts"
                    : "the last one it takes counts";
                for (std::size_t v = 1; v < f.values.size(); ++v) {
                    add(v, false, "\"" + f.name + "\" is written more than once: " + which);
                    out_.back().counted = counted;
                }
            }
        }

        /// The facts of an item whose kind's facts are not known, for looks alone.
        void check_looks(const std::string& owner, bool relationship, const Facts& facts)
        {
            for (std::size_t i = 0; i < facts.size(); ++i) {
                if (is_style_key(facts[i].name)) {
                    out_.push_back({ owner, relationship, i, std::nullopt, true, false,
                        fact_look_message(owner, relationship, facts[i]), std::nullopt });
                }
            }
        }

        /// The problem's words for a fact that is really a look, with the fact as it was written.
        static std::string fact_look_message(
            const std::string& owner, bool relationship, const Fact& f)
        {
            std::string entry = f.name;
            if (!f.values.empty()) {
                entry += " "
                    + (f.value_kind == FactValueKind::Text ? "\"" + f.values.front() + "\""
                                                           : f.values.front());
            }
            return look_message(owner, relationship, entry);
        }

        const Model& model_;
        const LibraryLookup& library_;
        const KindBaseResolver& bases_;
        const std::function<bool(std::string_view alias)>& skip_;
        std::vector<FactProblem>& out_;
        const MisquotedValue* misquoted_ = nullptr;
        bool looks_ = false;
        std::map<std::string, Entry, std::less<>> elements_;
        std::map<std::string, Entry, std::less<>> relationships_;
        std::map<std::string, Entry, std::less<>> plain_;
    };

} // namespace

std::vector<FactProblem> fact_problems(const Model& model, const LibraryLookup& library,
    const KindBaseResolver& bases, const std::function<bool(std::string_view alias)>& skip,
    const MisquotedValue& misquoted)
{
    std::vector<FactProblem> out;
    FactChecker checker(model, library, bases, skip, out);
    checker.misquoted(misquoted);
    for (const auto& e : model.elements) {
        checker.element(e);
    }
    for (const auto& r : model.relationships) {
        checker.relationship(r);
    }
    return out;
}

void keep_counted_values(Model& model, std::span<const FactProblem> problems)
{
    // A fact written n times has n - 1 such problems: the first collapses it, the rest find it
    // kept.
    auto needs = [](const Facts& facts, const FactProblem& p) {
        return p.fact < facts.size() && facts[p.fact].values.size() > 1
            && *p.counted < facts[p.fact].values.size();
    };
    auto keep = [](Facts& facts, const FactProblem& p) {
        auto& values = facts[p.fact].values;
        values = { std::move(values[*p.counted]) };
    };
    for (const auto& p : problems) {
        if (!p.counted) {
            continue;
        }
        if (p.relationship) {
            const Relationship* r = model.relationships.find(p.owner);
            if (!r || !needs(r->facts, p)) {
                continue;
            }
            Relationship updated = *r;
            keep(updated.facts, p);
            model.relationships.set(p.owner, std::move(updated));
        } else {
            const Element* e = model.elements.find(p.owner);
            if (!e || !needs(e->facts, p)) {
                continue;
            }
            Element updated = *e;
            keep(updated.facts, p);
            model.elements.set(p.owner, std::move(updated));
        }
    }
}

std::optional<dsl::ParseOptions> parse_options(const std::shared_ptr<const LibrarySet>& set)
{
    if (!set || std::ranges::all_of(set->libraries(), [](const ResolvedLibrary& l) {
            return builtin_bundle(l.use.name);
        })) {
        return std::nullopt;
    }
    dsl::ParseOptions options;
    options.libraries = [set](std::string_view alias) { return set->library(alias); };
    options.kind_bases = set->kind_bases();
    return options;
}

std::vector<FactProblem> LibraryCheck::fact_problems() const
{
    return library::fact_problems(
        model_, set_.lookup(), set_.kind_bases(), [&](std::string_view alias) {
            for (const auto& l : set_.libraries()) {
                if (l.use.alias == alias) {
                    return builtin_bundle(l.use.name) != nullptr;
                }
            }
            return false;
        });
}

// The edited item keeps its id, and the kinds and the elements its facts may name are the
// model's: checking it alone against the model as it is gives the answer, without a copy.
std::vector<FactProblem> LibraryCheck::edited_fact_problems(const Element& edited) const
{
    std::vector<FactProblem> out;
    const auto lookup = set_.lookup();
    const auto bases = set_.kind_bases();
    const std::function<bool(std::string_view)> none;
    FactChecker(model_, lookup, bases, none, out).reporting_looks().element(edited);
    return out;
}

std::vector<FactProblem> LibraryCheck::edited_fact_problems(const Relationship& edited) const
{
    std::vector<FactProblem> out;
    const auto lookup = set_.lookup();
    const auto bases = set_.kind_bases();
    const std::function<bool(std::string_view)> none;
    FactChecker(model_, lookup, bases, none, out).reporting_looks().relationship(edited);
    return out;
}

std::string facts_hint(std::span<const FactSpec> specs)
{
    std::string out;
    for (const auto& spec : specs) {
        if (!out.empty()) {
            out += "; ";
        }
        out += spec.name + ": ";
        switch (spec.type) {
        case FactType::Text:
            out += "a text in quotes";
            break;
        case FactType::Element:
            out += "an element";
            break;
        case FactType::Elements:
            out += "elements, one per line";
            break;
        case FactType::Values:
        case FactType::Bool:
            out += quote_list(fact_words(spec));
            break;
        }
    }
    return out;
}

std::vector<ElementFactChoices> LibraryCheck::element_fact_choices(const Element& element) const
{
    std::vector<ElementFactChoices> out;
    const KindBaseResolver bases = set_.kind_bases();
    auto label = [](const Element& e) {
        const bool named = !e.name.empty() && e.name != last_name(e.id);
        return named ? e.name + " (" + e.id + ")" : e.id;
    };
    for (const auto& spec :
        element_fact_specs(model_.kinds, element.written_kind(), set_.lookup(), bases)) {
        if (spec.type != FactType::Element) {
            continue;
        }
        ElementFactChoices& choices = out.emplace_back();
        choices.fact = spec.name;
        choices.description = spec.description;
        const bool deployed_only = c4_offers_deployed_only(model_, element, spec.name);
        for (const auto& e : model_.elements) {
            if (e.id != element.id && (!deployed_only || c4_deployable(model_, bases, e))) {
                choices.elements.push_back({ e.id, label(e) });
            }
        }
        // What is written, when it is not offered, so a picker does not show the fact as unsaid.
        const Fact* written = find_fact(element.facts, spec.name);
        if (!written || written->values.empty()) {
            continue;
        }
        const std::string& value = written->values.back(); // the one that counts
        if (std::ranges::find(choices.elements, value, &ElementFactChoices::Option::id)
            != choices.elements.end()) {
            continue;
        }
        const Element* named = model_.elements.find(value);
        choices.elements.push_back({ value, named ? label(*named) : value, false });
    }
    return out;
}

void LibraryCheck::mark_element_facts(const Element& existing, Element& updated) const
{
    if (updated.facts == existing.facts) {
        return;
    }
    const auto specs = element_fact_specs(
        model_.kinds, updated.written_kind(), set_.lookup(), set_.kind_bases());
    for (auto& fact : updated.facts) {
        const FactSpec* spec = find_fact_spec(specs, fact.name);
        if (!spec || (spec->type != FactType::Element && spec->type != FactType::Elements)) {
            continue;
        }
        if (fact.value_kind != FactValueKind::Word || fact.values.empty()) {
            continue;
        }
        if (std::ranges::all_of(
                fact.values, [&](const std::string& v) { return model_.elements.contains(v); })) {
            fact.value_kind = FactValueKind::Element;
        }
    }
}

std::string_view table_drawn(
    const std::vector<KindDef>& kinds, const std::string& kind, const KindResolver& library_kinds)
{
    auto as_table = [](std::string_view shape) -> std::string_view {
        if (shape == "table") {
            return "table";
        }
        if (shape == "row") {
            return "row";
        }
        return { };
    };
    const std::optional<DeclaredKind> declared = declared_kind(kinds, kind);
    if (declared && declared->shape) {
        return as_table(*declared->shape);
    }
    const std::string& root = declared && declared->kind ? *declared->kind : kind;
    if (root.find(':') == std::string::npos || !library_kinds) {
        return { };
    }
    const std::optional<KindArt> art = library_kinds(root);
    if (!art) {
        return { };
    }
    // The base shape it is drawn on: its outline, which its own library shape may give, else its
    // shape.
    if (art->outline) {
        return as_table(*art->outline);
    }
    return art->shape ? as_table(*art->shape) : std::string_view { };
}

std::optional<CompartmentDef> manifest_compartment(const Json& entry)
{
    const std::string* name = compartment_entry_name(entry);
    if (!name || !is_compartment_name(*name)) {
        return std::nullopt;
    }
    CompartmentDef c;
    c.name = *name;
    if (entry.is_object()) {
        if (const std::string* title = string_of(entry.get("title"))) {
            c.title = *title;
        }
        if (const Json* keep = entry.get("keepEmpty"); keep && keep->is_bool()) {
            c.keep_empty = keep->as_bool();
        }
        const std::string* placement = string_of(entry.get("placement"));
        c.corner = placement && *placement == "corner";
    }
    return c;
}

std::vector<KindCompartment> manifest_compartments(std::span<const Json* const> kind_and_bases)
{
    std::vector<KindCompartment> out;
    std::unordered_map<std::string, std::size_t> places;
    for (const Json* kind : std::views::reverse(kind_and_bases)) {
        const Json* list = kind->get("compartments");
        if (!list || !list->is_array()) {
            continue;
        }
        for (const Json& entry : list->as_array()) {
            const auto said = manifest_compartment(entry);
            if (!said) {
                continue;
            }
            const auto [place, added] = places.try_emplace(said->name, out.size());
            if (added) {
                out.push_back({ said->name, std::nullopt, false, false });
            }
            KindCompartment& c = out[place->second];
            if (said->title) {
                c.title = said->title->empty() ? std::nullopt : said->title;
            }
            c.keep_empty = said->keep_empty.value_or(c.keep_empty);
            c.corner = c.corner || said->corner;
        }
    }
    return out;
}

std::optional<std::vector<KindCompartment>> manifest_kind_compartments(
    const Json& manifest, std::string_view id)
{
    const Json* found = manifest.get("kinds");
    const Json* kinds = found && found->is_object() ? found : nullptr;
    const Json* k = kinds ? kinds->get(id) : nullptr;
    if (!k || !k->is_object()) {
        // A shape that draws a kind has that kind's compartments.
        const Json* shapes = manifest.get("shapes");
        const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
        const std::string* drawn
            = shape && shape->is_object() ? string_of(shape->get("kind")) : nullptr;
        k = drawn && kinds ? kinds->get(*drawn) : nullptr;
        // One that draws a built-in kind (c4's `person`) has none, as that kind has none.
        if (drawn && (!k || !k->is_object()) && kind_shape(*drawn)) {
            return std::vector<KindCompartment> { };
        }
        if (!k || !k->is_object()) {
            return std::nullopt;
        }
    }
    // Up the kinds it is built on, as LibrarySet::kind goes, up to one met already.
    std::vector<const Json*> line { k };
    std::unordered_set<const Json*> seen { k };
    while (true) {
        const std::string* up = string_of(line.back()->get("kind"));
        const Json* parent = up ? kinds->get(*up) : nullptr;
        if (!parent || !parent->is_object() || !seen.insert(parent).second) {
            break;
        }
        line.push_back(parent);
    }
    return manifest_compartments(line);
}

std::optional<std::vector<std::string>> kind_compartments(
    const std::vector<KindDef>& kinds, const std::string& kind, const KindResolver& library_kinds)
{
    std::vector<std::string> out = declared_compartments(kinds, kind);
    // The kind the declared ones come down to.
    std::string root = kind;
    for (std::size_t n = 0; n <= kinds.size(); ++n) {
        const KindDef* def = find_kind(kinds, root);
        if (!def) {
            break;
        }
        if (!def->base) {
            return out;
        }
        root = *def->base;
    }
    if (find_kind(kinds, root)) {
        return out; // a cycle of bases
    }
    if (root.find(':') == std::string::npos) {
        if (!kind_shape(root)) {
            return std::nullopt; // not a built-in kind
        }
        return out;
    }
    std::optional<KindArt> art = library_kinds ? library_kinds(root) : std::nullopt;
    if (!art) {
        return std::nullopt;
    }
    std::vector<std::string> names;
    std::unordered_set<std::string> had;
    for (const auto& c : art->compartments) {
        names.push_back(c.name);
        had.insert(c.name);
    }
    for (auto& name : out) {
        if (had.insert(name).second) {
            names.push_back(std::move(name));
        }
    }
    return names;
}

} // namespace dd::library
