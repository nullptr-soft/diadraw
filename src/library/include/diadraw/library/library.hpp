#pragma once

// Shape libraries, a port of packages/library: semver ranges, manifests and their checks,
// bundles (built libraries), the set of libraries a document uses (art for the renderer, the
// palette, fragments, mappings) and resolution against sources. Bundles stay JSON values, so
// they round-trip exactly (key order included) and integrity hashes hold.
//
// Everything here is portable; reading the cache and the lockfile from disk is up to hosts.

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::dsl {
struct ParseOptions;
} // namespace dd::dsl

namespace dd::library {

// ── semver ─────────────────────────────────────────────────────────────────────────────────────

struct Version {
    double major = 0, minor = 0, patch = 0;
    /// Pre-release identifiers: numbers or strings.
    std::vector<std::variant<double, std::string>> pre;
};

/// Reads a version such as `1.2.3` or `v1.2.3-rc.1`, or nothing when it is not one.
std::optional<Version> parse_version(std::string_view text);
/// Whether the text is a full version.
bool is_version(std::string_view text);
/// Orders two versions as semver does: below, at or above zero as `a` comes before, with or after
/// `b`.
int compare_versions(const Version& a, const Version& b);
/// Whether the text is a range that `satisfies` can test, such as `^1.2` or `>=1 <3 || 5.x`.
bool is_valid_range(std::string_view range);
/// Whether a version is in a range, by any of the alternatives between `||` that can be read. A
/// version that cannot be read never fits. An alternative that cannot be read is skipped, so a
/// range that is_valid_range refuses can still fit. A prerelease fits only an alternative that
/// names a prerelease of the same major.minor.patch.
bool satisfies(std::string_view version, std::string_view range);
/// The highest version satisfying the range.
std::optional<std::string> max_satisfying(
    const std::vector<std::string>& versions, std::string_view range);

// ── manifests ──────────────────────────────────────────────────────────────────────────────────

/// The file a library's source folder is described by.
inline constexpr const char* kManifestFile = "diadraw-library.json";

struct ManifestIssue {
    bool error = true; ///< else a warning
    std::string message;
    std::optional<std::string> path;
};

/// Whether the text can name a library: lowercase, as npm names packages, with or without a scope.
bool is_library_name(std::string_view name);
/// Checks a manifest (source or built); returns every problem rather than stopping at one.
std::vector<ManifestIssue> validate_manifest(const Json& manifest);
/// Checks the fragments of a built library: each must parse inside `model { … }`.
std::vector<ManifestIssue> validate_fragments(const Json& bundle, const std::string& alias = "lib");
/// Fills a fragment's placeholders. Unset parameters take their default, else their name.
std::string expand_fragment(const Json& fragment,
    const std::map<std::string, std::string, std::less<>>& values, const std::string& alias);

enum class LicenseStatus { Allowed, Restricted, Disallowed, Unknown };
struct LicenseCheck {
    LicenseStatus status;
    std::string reason;
};
/// The status as JSON writes it, such as `allowed`.
const char* to_string(LicenseStatus status);
/// Licences a library may carry and still be shipped with DiaDraw. `check_license` also allows two
/// vendor exceptions that are not on this list: the built-in gcp library's Google Cloud icons and
/// the built-in aws library's AWS architecture icons.
const std::vector<std::string>& allowed_licenses();
/// Whether a library with this manifest may be shipped with DiaDraw, by its licence, and why.
LicenseCheck check_license(const Json& manifest);

// ── kind facts ─────────────────────────────────────────────────────────────────────────────────

/// The facts a manifest entry declares (a kind's, a relationship kind's or `plainRelationship`'s
/// `facts` object), in manifest order. Entries validate_manifest reports as errors are left out.
std::vector<FactSpec> read_fact_specs(const Json* facts);
/// Whether a fact cannot be called `name`: a clause keyword of a declaration (`on`, `tag`, …),
/// which the parser reads as that clause, or a style key (is_style_key).
bool is_reserved_fact_name(std::string_view name);
/// Whether `name` is a style key, an element's or a line's (`fill`, `dashed`, `participant`): a
/// look, which a declaration states in a style rule, never as a clause. Every style key is
/// reserved for every item, as style rules take either list's keys.
bool is_style_key(std::string_view name);
/// What a look written as a clause says, `entry` being the clause (`fill "#f00"`): it goes in a
/// style rule, on the element `owner`, or on a line once it is named; a key only the other item
/// takes (`endArrow` on an element) says whose look it is.
std::string look_message(std::string_view owner, bool relationship, std::string_view entry);
/// The words of `values` (or `true` and `false` for a bool), in order: what a value is checked
/// against and completed from. Empty for text and element facts.
std::vector<std::string> fact_words(const FactSpec& spec);

/// `a, b or c`: the words of a list joined, unquoted, as the messages about facts name them.
std::string quote_list(const std::vector<std::string>& words);

/// The manifest of the library the document uses as `alias`, or nullptr.
using LibraryLookup = std::function<const Json*(std::string_view alias)>;

/// The facts an element of `kind` (as written: a declared kind, a library's) may state: those of
/// each library kind in its lineage (kind_lineage through `kinds` and `bases`), nearest first,
/// each name once.
std::vector<FactSpec> element_fact_specs(const std::vector<KindDef>& kinds, std::string_view kind,
    const LibraryLookup& library, const KindBaseResolver& bases);
/// The facts a relationship may state: its library kind's (through declared kinds), or for a
/// plain line (no kind) the `plainRelationship` facts of the library its source's kind is from.
std::vector<FactSpec> relationship_fact_specs(const Model& model, const Relationship& relationship,
    const LibraryLookup& library, const KindBaseResolver& bases);
/// The facts a plain line (one without a kind) takes: the `plainRelationship` facts of the
/// library of its source's kind, whose kind lineage is `source_lineage`.
std::vector<FactSpec> plain_line_fact_specs(
    std::span<const std::string> source_lineage, const LibraryLookup& library);

/// A fact clause that its item's kind does not declare, or whose value the declaration does not
/// take.
struct FactProblem {
    /// The element's id, or the relationship's.
    std::string owner;
    bool relationship = false;
    /// The fact's index in the item's `facts`.
    std::size_t fact = 0;
    /// For a value: its index in the fact's `values`; none for the fact as a whole.
    std::optional<std::size_t> value;
    bool error = false;
    /// A fact its kind does not declare, with no declared fact close to its name: on a line of its
    /// own it may be a statement written wrong, which dsl::fact_problem_message, knowing where the
    /// clause is, adds to the message, or reports as a declaration missing its `=` when the value
    /// is a kind (`b person`).
    bool statement = false;
    std::string message;
    /// For a single-valued fact written more than once: the index in its `values` of the value that
    /// counts, the last one its kind takes (or the last one, when it takes none of them).
    /// keep_counted_values leaves the fact that one value.
    std::optional<std::size_t> counted;
};

/// Whether a fact's value was written in quotes where its kind takes a word, or the other way
/// round, when the fact's other values were not (a fact keeps the first clause's `value_kind`).
using MisquotedValue = std::function<bool(
    std::string_view owner, bool relationship, std::string_view fact, std::size_t value)>;

/// The fact problems of a model whose libraries `library` finds: an unknown fact (with the
/// facts the kind has), a value not in the list (with the ones it takes), a text written as a
/// word or the other way round, a single-valued fact written more than once (at each value after
/// the first, with the value that counts), an element that is not in the model. Facts of items
/// whose kinds come from no library `library` finds are left out, as are those of libraries
/// `skip` says are checked elsewhere. Values `misquoted` names, which its caller has reported,
/// are not taken and not reported again.
std::vector<FactProblem> fact_problems(const Model& model, const LibraryLookup& library,
    const KindBaseResolver& bases, const std::function<bool(std::string_view alias)>& skip = { },
    const MisquotedValue& misquoted = { });

/// Leaves each single-valued fact written more than once (a problem with `counted`) the one value
/// that counts, once its problems are reported: what is drawn, exported and edited is that value.
void keep_counted_values(Model& model, std::span<const FactProblem> problems);

// ── bundles ────────────────────────────────────────────────────────────────────────────────────

struct SvgArt {
    std::string body;
    std::string view_box;
    double width = 0, height = 0;
};
/// Makes SVG markup safe to inline: the first `<svg>` element read into an allowlist of SVG
/// elements and attributes and written back out escaped, so no scripts, event handlers, styles,
/// foreign objects, animation or external references; ids prefixed. The inner markup and the view
/// box; nullopt without an `<svg>` or without a size.
std::optional<SvgArt> sanitize_svg(std::string_view svg, const std::string& id_prefix);
/// The same rules for the inner markup of an `<svg>` (a bundle's shape drawing). Without a prefix
/// it is idempotent: a sanitised drawing comes back as it is.
std::string sanitize_svg_body(std::string_view body, std::string_view id_prefix = { });

/// Reads a file next to the manifest; nullopt when missing.
using FileReader = std::function<std::optional<std::string>(const std::string& path)>;

struct BuildResult {
    std::optional<Json> bundle;
    std::vector<ManifestIssue> issues;
};
/// Builds a library from its source manifest: SVG files read, sanitised and inlined, fragment
/// files read, and the whole checked (structure, fragments, licence).
BuildResult build_bundle(const Json& manifest, const FileReader& read);
/// Parses a built library (the JSON text of a bundle); nullopt when it is not one.
[[nodiscard]] std::optional<Json> parse_bundle(std::string_view text);
/// Why parse_bundle does not read text that is a bundle by its format: the first error of its
/// manifest, as `path: message`. Nothing for a bundle it reads, and for text that is no bundle.
[[nodiscard]] std::optional<std::string> bundle_fault(std::string_view text);
/// Canonical JSON for a bundle (`JSON.stringify(bundle, null, 1)` and a newline): what integrity
/// hashes cover.
std::string serialize_bundle(const Json& bundle);

// ── the libraries a document uses ──────────────────────────────────────────────────────────────

/// What the renderer needs to draw a library shape, and what the palette shows.
struct Art {
    ShapeArt shape;
    std::optional<std::string> kind;
    std::string label;
};

struct PaletteItem {
    std::string type; ///< `shape`, `composite`, `kind` or `fragment`
    std::string alias;
    std::string library;
    std::string id;
    /// `alias:id`, what `shape` refers to (or, for a kind, what an element is declared as).
    std::string ref;
    std::string label;
    std::string category;
    /// The kind of the element the item adds: built-in (`component`) or a library's (`alias:id`).
    std::optional<std::string> kind;
    std::vector<std::string> keywords;
    std::optional<Art> art;
    std::optional<std::string> description;
};

/// A notation a library declares: another way to draw its kinds, which a view picks.
struct NotationInfo {
    std::string ref; ///< `alias:name`, what `notation` names
    std::string label;
    std::optional<std::string> description;
};

struct ResolvedLibrary {
    LibraryUse use;
    std::shared_ptr<const Json> bundle;
};

class LibrarySet {
public:
    /// A set with no libraries.
    LibrarySet();
    /// A set of these libraries. When two have one alias, the later one is found by it.
    explicit LibrarySet(std::vector<ResolvedLibrary> libraries);

    /// The libraries, as they were given.
    [[nodiscard]] const std::vector<ResolvedLibrary>& libraries() const { return libraries_; }
    /// The aliases the document gives its libraries.
    [[nodiscard]] std::vector<std::string> aliases() const;
    /// The manifest of the library with this alias, or nullptr.
    [[nodiscard]] const Json* library(std::string_view alias) const;
    /// Art for `alias:shape`; nullopt for base shapes and unknown references.
    [[nodiscard]] std::optional<Art> art(std::string_view ref, int depth = 0) const;
    /// Whether a drawing is found for the reference.
    [[nodiscard]] bool has(std::string_view ref) const { return art(ref).has_value(); }
    /// The element kind `alias:kind` a library adds; nullopt for built-in kinds and unknown ones.
    /// A shape whose manifest entry names a `kind` is a kind as well, drawn with that shape.
    /// With `notation` (`alias:name`), drawn the way that notation of its library draws it.
    [[nodiscard]] std::optional<KindArt> kind(
        std::string_view ref, std::string_view notation = { }) const;
    /// Whether `alias:kind` is a kind of a library: its manifest says so, without building it.
    [[nodiscard]] bool has_kind(std::string_view ref) const;
    /// What a kind (or, with `relationship`, a relationship kind) the library renamed is written as
    /// now, with the document's alias (`b:boundary trigger timer`); nullopt when it renamed none.
    /// With `kind_only`, the kind alone (renamed_spelling).
    [[nodiscard]] std::optional<std::string> renamed(
        std::string_view ref, bool relationship = false, bool kind_only = false) const;
    /// How a relationship kind whose direction is a fact writes a line to both ends (its manifest's
    /// `twoWay`: `towards both` for bpmn's association); nullopt for one drawn by `<-[kind]->`.
    [[nodiscard]] std::optional<std::string> two_way(std::string_view ref) const;
    /// The kinds of the library that can be declared and are built on the kind `ref`, as
    /// `alias:id`: `bpmn:start`, `bpmn:catch` … for the abstract `bpmn:event`.
    [[nodiscard]] std::vector<std::string> kinds_built_on(std::string_view ref) const;
    /// The facts an element of library kind `ref` may state, its own and those of the kinds it is
    /// built on, nearest first: a notation reads one with `fact_value(element.facts, specs,
    /// "trigger")`. Read once per kind where it is needed; kind() leaves them out, as it is on the
    /// render path.
    [[nodiscard]] std::vector<FactSpec> kind_facts(std::string_view ref) const;
    /// Whether some library of the set has a kind or shape drawn as a category set or an exclusive
    /// arc (base or outline `category` or `arc`), worked out once: without one, only a document's
    /// own shapes can make one.
    [[nodiscard]] bool draws_sets() const { return draws_sets_; }
    /// A resolver for the renderer.
    [[nodiscard]] ShapeResolver resolver() const;
    /// The theme `alias:name` declares, its `extends` written as the renderer resolves it.
    [[nodiscard]] std::optional<ThemeDef> theme(std::string_view ref) const;
    /// Why `alias:name` is not a theme to draw with, for a library the set has: it has no such
    /// theme, or the theme cannot be read (one written in an older form). Nullopt when it can, or
    /// when the set has no library under the alias.
    [[nodiscard]] std::optional<std::string> theme_problem(std::string_view ref) const;
    /// Every library theme, as `alias:name`.
    [[nodiscard]] std::vector<std::string> theme_refs() const;
    /// A function that finds the set's themes. It holds a copy of the set, so it may outlive this
    /// one.
    [[nodiscard]] ThemeResolver theme_resolver() const;
    /// The relationship kind `alias:kind` a library adds (`-[uml:inherits]->`): the style its
    /// notation draws with. Nullopt for unknown ones.
    /// With `notation` (`alias:name`), the style that notation of its library draws it with.
    [[nodiscard]] std::optional<Style> relationship_kind(
        std::string_view ref, std::string_view notation = { }) const;
    /// Whether the reference names a relationship kind of a library.
    [[nodiscard]] bool has_relationship_kind(std::string_view ref) const
    {
        return relationship_entry(ref) != nullptr;
    }
    /// The ends the relationship kind `alias:kind` presets (its manifest's `ends`), source then
    /// target. Nullopt for unknown kinds and kinds that preset none.
    [[nodiscard]] std::optional<std::pair<RelationshipEnd, RelationshipEnd>> relationship_ends(
        std::string_view ref) const;
    /// What the relationship kind `alias:kind` draws from its lines' ends and facts (`endArrows`,
    /// `factStyles` in its manifest entry); nullopt when it declares neither.
    /// With `notation` (`alias:name`), what that notation of its library draws instead.
    [[nodiscard]] std::optional<LineNotation> line_notation(
        std::string_view ref, std::string_view notation = { }) const;
    /// The multiplicities an end of a line of kind `alias:kind` offers, each with how a picker
    /// shows it (`1..*  one or more`): those its manifest's `endArrows` draw as an arrowhead of
    /// their own (an entry with an `arrow`), in its order (a crow's foot each for `er:relates`).
    /// Empty for other kinds.
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> end_multiplicities(
        std::string_view ref) const;
    /// The line kinds the canvas draws between elements of given kinds (their manifests'
    /// `connects`), in library and manifest order: what a line drawn on the canvas becomes.
    [[nodiscard]] std::vector<LineConnection> line_connections() const;
    /// Every library relationship kind, as `alias:name` and its label, in library and manifest
    /// order.
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> relationship_kinds() const;
    /// A function that finds the set's relationship kinds. It holds a copy of the set, as
    /// theme_resolver's does.
    [[nodiscard]] RelationshipKindResolver relationship_kind_resolver() const;
    /// The notation `alias:name` a library declares (`notation er:chen` in a view); nullopt for
    /// unknown ones.
    [[nodiscard]] std::optional<NotationInfo> notation(std::string_view ref) const;
    /// Every library notation, in library and manifest order.
    [[nodiscard]] std::vector<NotationInfo> notations() const;
    /// Why `alias:name` is not a notation to draw with, for a library the set has; nullopt when it
    /// is one, or when the set has no library under the alias.
    [[nodiscard]] std::optional<std::string> notation_problem(std::string_view ref) const;
    /// The set's manifests by alias, for the fact functions above.
    [[nodiscard]] LibraryLookup lookup() const;
    /// What each library kind is built on (KindArt::base), for kind_lineage, and whether it can
    /// contain other elements.
    [[nodiscard]] KindBaseResolver kind_bases() const;
    /// Shapes, kinds, themes and relationship kinds together, what sessions and the renderer take.
    [[nodiscard]] LibraryArt renderer() const;
    /// Everything of the libraries that can be put on a canvas, for a palette to list.
    [[nodiscard]] std::vector<PaletteItem> palette() const;
    /// The palette items an element can be declared as: the libraries' kinds, and their shapes that
    /// say which kind they draw (`bpmn:user_task`), a shape left out when a kind has its name.
    [[nodiscard]] static std::vector<PaletteItem> kind_items(
        const std::vector<PaletteItem>& palette);
    /// A library's fragment, a ready piece of a diagram, or nullptr.
    [[nodiscard]] const Json* fragment(std::string_view alias, std::string_view id) const;
    /// A fragment's text with its placeholders filled.
    [[nodiscard]] std::optional<std::string> expand(std::string_view alias, std::string_view id,
        const std::map<std::string, std::string, std::less<>>& values = { }) const;
    /// Shape names in another format (`plantuml`, `drawio`, `bpmn`…) → `alias:shape`.
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> mapping(
        std::string_view format) const;

private:
    /// kind(): what the manifest entry says.
    std::optional<KindArt> kind_entry(std::string_view ref, std::string_view notation = { }) const;
    /// The kind `alias:kind` is built on, read from its manifest entry alone: what kind_bases()
    /// and the facts' lineage need, without building the kind and its drawing.
    std::optional<std::string> kind_base(std::string_view ref) const;
    /// What the kind `alias:kind` says of `canContain`, from its manifest entry alone.
    std::optional<bool> kind_can_contain(std::string_view ref) const;
    /// The manifest entry of the relationship kind `alias:kind`, or null.
    const Json* relationship_entry(std::string_view ref) const;
    /// relationship_entry() with the notation's drawing of it laid over, kept in `drawn`; the
    /// manifest's own entry without a notation, or when the notation does not draw it.
    const Json* relationship_entry(
        std::string_view ref, std::string_view notation, std::optional<Json>& drawn) const;
    std::string dependency_ref(const Json& lib, std::string_view ref) const;
    /// A kind's `drawing`, its parts' drawings read from the library `lib` used under `alias`.
    static KindDrawing kind_drawing(const Json& lib, const std::string& alias, const Json* kinds,
        const std::string& id, const Json& drawing);
    /// What a library's own `kind` field (on a shape or composite) means as an element kind.
    std::optional<std::string> kind_ref(
        const Json& lib, const std::string& alias, const Json* kind) const;

    std::vector<ResolvedLibrary> libraries_;
    std::vector<std::pair<std::string, std::shared_ptr<const Json>>> by_alias_;
    bool draws_sets_ = false;
    /// Each kind as kind() built it, drawing included: layout, rendering and the checks look a kind
    /// up for every element on every edit. A set never changes once built, so its copies (the
    /// resolvers hold one) share the cache.
    struct KindCache;
    std::shared_ptr<KindCache> kind_cache_; // made with the set; null only in a moved-from one
};

/// A palette item as JSON, as the apps get it.
Json to_json(const PaletteItem& item);

/// A `shape alias.x` or `= alias.x` whose library is used but has no such shape or kind, in an
/// element or in a `kind` declaration.
struct UnknownReference {
    ElementId
        element; ///< empty for a reference in a kind declaration; a relationship's id for its kind
    bool kind = false; ///< the element's kind (or the declared kind's base), else its shape
    std::string ref;
    /// The declared kind whose base or shape this is; empty for an element's.
    std::string declared_kind;
    /// About a relationship (its kind, `-[uml:inherits]->`, or how it is drawn), `element` naming
    /// it.
    bool relationship = false;
    /// A `shape` in the style block at this index of `model.styles`, or with `kind`, the kind its
    /// selector names; `element` is then the selector as written after `style` (`shop.db`,
    /// `relationship acme.flow`), when it names something.
    std::optional<std::size_t> style_rule { };
    /// What to say in place of the usual "No … in its library", when there is more to say.
    std::string note { };
    /// A mistake the core reports as an error for a built-in library: the bare spelling of a
    /// relationship kind's rule, or an element's line in a compartment its kind lacks. Hosts report
    /// it as an error too.
    bool error = false;
    /// For a rule of a theme the document declares: that theme's index in `model.themes`, and
    /// `style_rule` the rule's index in its `rules`.
    std::optional<std::size_t> theme { };
    std::string theme_name { };
    /// The problem in words, for a diagnostic.
    [[nodiscard]] std::string message() const
    {
        if (!note.empty()) {
            return note;
        }
        return std::string("No ")
            + (relationship ? "relationship kind"
                    : kind  ? "kind"
                            : "shape")
            + " \"" + ref + "\" in its library";
    }
    /// Where it is written: the element's id, or `kind name`.
    [[nodiscard]] std::string owner() const
    {
        if (style_rule && theme) {
            return "theme " + theme_name + ", style " + element;
        }
        if (style_rule) {
            return element.empty() ? "a style block" : "style " + element;
        }
        return declared_kind.empty() ? element : "kind " + declared_kind;
    }
};
/// Why a library's manifest does not have `alias:id` as an element kind, written as an element's
/// kind or as the base of a `kind` declaration (kind_miss).
struct KindMiss {
    enum class Why {
        Unknown, ///< nothing of that name; `now` is the library's closest kind, if any
        Renamed, ///< an old name; `now` is what to write
        Relationship, ///< the library's relationship kind, written on an element
        Shape, ///< only a look (a shape, a composite, or any name of an open library)
    };
    Why why = Why::Unknown;
    std::string now;
    /// Whether it is an error. All others are warnings.
    [[nodiscard]] bool error() const { return why == Why::Renamed; }
    /// What to say of `ref` (`alias:id`) on the element `element`, or as the base of `kind
    /// declared` (`element` empty then).
    [[nodiscard]] std::string message(
        std::string_view ref, std::string_view element, std::string_view declared) const;
};
/// What is wrong with `alias:id` as an element kind of the library `lib` (`declared`: as the base
/// of a `kind` declaration, which may also be the library's relationship kind); nullopt when the
/// library has the kind. library::LibraryCheck::unknown_references says this of every library, and
/// lowering of the built-in ones, so the two say the same (dsl::reported_by_parse).
[[nodiscard]] std::optional<KindMiss> kind_miss(
    const Json& lib, std::string_view alias, std::string_view id, bool declared);

/// What lowering needs to resolve and check the facts of the libraries of `set` that are not
/// built in (dsl::ParseOptions), sharing `set`; nullopt when every library is built in, as
/// lowering knows those. A host parses a document again with them once it has resolved its
/// libraries, and then need not report LibraryCheck::fact_problems.
[[nodiscard]] std::optional<dsl::ParseOptions> parse_options(
    const std::shared_ptr<const LibrarySet>& set);

/// What each fact of `specs` takes, for an inspector's hint: `trigger: none, message or timer;
/// note: a text in quotes; by: an element`. Empty for none.
std::string facts_hint(std::span<const FactSpec> specs);
/// An element fact (one that names an element) that an element's kind declares, with the
/// elements an inspector's picker offers for it.
struct ElementFactChoices {
    std::string fact;
    std::string description;
    /// An element it may name, by its full id, and what a picker shows for it: its name and its
    /// id (`API (bank.api)`), or its id alone when it has no name of its own.
    struct Option {
        ElementId id;
        std::string label;
        /// False for the one the fact names as written when it is not offered (an instance of a
        /// person, a name that is not an element's): listed last, so a picker shows what is
        /// written.
        bool offered = true;
        bool operator==(const Option&) const = default;
    };
    /// The elements it may name, in the model's order: every other element, or for a c4
    /// instance's `of` the systems, containers, databases and queues (and kinds built on them);
    /// then what the fact says, if it is none of those.
    std::vector<Option> elements;
    bool operator==(const ElementFactChoices&) const = default;
};

/// One entry of a manifest kind's `compartments`, a name or an object, and what it says; nothing
/// for one no compartment can be called.
[[nodiscard]] std::optional<CompartmentDef> manifest_compartment(const Json& entry);

/// The compartments of a manifest's kind, given its entry and then those of the kinds it is built
/// on, the nearest first. The furthest's come first; a kind that repeats one keeps its place and
/// changes only what it says of it, as a document's kind does (declared_compartment_defs).
[[nodiscard]] std::vector<KindCompartment> manifest_compartments(
    std::span<const Json* const> kind_and_bases);

/// The compartments of the kind `id` of a library's manifest (or of the kind a shape `id` draws),
/// those of the manifest's kinds it is built on first; nothing when the manifest has no such kind.
[[nodiscard]] std::optional<std::vector<KindCompartment>> manifest_kind_compartments(
    const Json& manifest, std::string_view id);

/// The compartments an element of `kind` may have lines in: those of the declared kinds it is
/// built on (see declared_compartments), after the library kind they come down to, whose
/// compartments `library_kinds` gives; only the declared ones for a built-in kind. Nothing when
/// the kind is not known (an unknown kind, or a library kind `library_kinds` does not have).
[[nodiscard]] std::optional<std::vector<std::string>> kind_compartments(
    const std::vector<KindDef>& kinds, const std::string& kind, const KindResolver& library_kinds);

/// "table" or "row" when elements of `kind` are drawn on that base shape: the first `shape` a
/// declared kind on the way down gives, else the shape of the library kind it comes down to
/// (`er:entity`, `er:attribute`), which `library_kinds` gives; else empty. A table's rows and a
/// row's parts are elements inside it, so neither takes compartment lines.
[[nodiscard]] std::string_view table_drawn(
    const std::vector<KindDef>& kinds, const std::string& kind, const KindResolver& library_kinds);

/// A model checked against the libraries of a set: the facts its items state, what it names that
/// the libraries do not have, and what an inspector offers and writes for facts that name
/// elements. Holds the model and the set by reference, so both must outlive it. The model may not
/// be a temporary; the set may, when it is made in the expression that checks against it
/// (`LibraryCheck(model, acme_set()).unknown_references()`), since it lives until the check
/// returns.
class LibraryCheck {
public:
    /// A check of `model` against `set`, both held by reference (see above for when the set may be
    /// a temporary).
    explicit LibraryCheck(const Model& model, const LibrarySet& set)
        : model_(model)
        , set_(set)
    {
    }
    LibraryCheck(Model&&, const LibrarySet&) = delete;
    LibraryCheck(const Model&&, const LibrarySet&) = delete;

    /// library::fact_problems for a document's libraries on disk: the core reports the built-in
    /// libraries' itself (lowering), so hosts add these.
    [[nodiscard]] std::vector<FactProblem> fact_problems() const;
    /// The fact problems of one item as an inspector edits it: the model with `edited` in place of
    /// the item of its id, every library of the set checked (built-in ones too), and a fact named
    /// like a style key reported as the look it is.
    [[nodiscard]] std::vector<FactProblem> edited_fact_problems(const Element& edited) const;
    /// The same for a line.
    [[nodiscard]] std::vector<FactProblem> edited_fact_problems(const Relationship& edited) const;

    /// The facts of `element`'s kind (element_fact_specs) that name one element, each with its
    /// choices; empty for a kind that declares none. Completion offers the same elements.
    [[nodiscard]] std::vector<ElementFactChoices> element_fact_choices(
        const Element& element) const;
    /// When the facts of `updated` differ from `existing`'s, marks each of them that names
    /// elements (Element or Elements in its kind's element_fact_specs) and is written as words
    /// that are all elements' ids (picked, or typed) as an element reference, so the text writes
    /// the shortest name that reaches each. A fact with no value stays as it is. The element
    /// inspector applies it to its update (the WebAssembly Session.markElementFacts).
    void mark_element_facts(const Element& existing, Element& updated) const;

    /// Library references in the model that the set cannot resolve. References to libraries the
    /// set does not have are left out: the `import` is what is reported for those.
    [[nodiscard]] std::vector<UnknownReference> unknown_references() const;

private:
    const Model& model_;
    const LibrarySet& set_;
};

/// Where installed libraries come from; sources read local data and never fetch.
struct LibrarySource {
    std::function<std::vector<std::string>(const std::string& name)> versions;
    std::function<std::shared_ptr<const Json>(const std::string& name, const std::string& version)>
        load;
};

/// A source over bundles held in memory.
LibrarySource memory_source(std::vector<std::shared_ptr<const Json>> bundles);
/// The libraries that ship with DiaDraw.
LibrarySource builtin_source();

struct LockedLibrary {
    std::string version;
    /// Where `lib install` gets it from: a path, a URL or `builtin`.
    std::string resolved;
    std::optional<std::string> integrity;
};
/// `diadraw-lock.json`: the version each `name@range` resolved to.
struct Lockfile {
    std::map<std::string, LockedLibrary, std::less<>> libraries;
};
/// Reads a lockfile, or nothing when it is not one of the version DiaDraw writes.
std::optional<Lockfile> parse_lockfile(std::string_view text);

struct UnresolvedLibrary {
    LibraryUse use;
    std::string message;
};
struct Resolution {
    LibrarySet set;
    std::vector<UnresolvedLibrary> unresolved;
};
/// Sources in order: the first with a satisfying version wins (lockfile pins win first).
Resolution resolve_uses(const std::vector<LibraryUse>& uses,
    const std::vector<LibrarySource>& sources, const Lockfile* lock = nullptr);

} // namespace dd::library
