#pragma once

// The libraries that ship with DiaDraw (c4, bpmn, the PlantUML standard-library sets), compiled
// in from assets/builtin/ (tools/gen/builtin_libraries.mjs). The full library module (manifests,
// resolver, lockfile) builds on these.

#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/model/model.hpp"

namespace dd::library {

/// One of a built-in library's PlantUML include patterns: `format` is the mapping it is under
/// (`plantuml-include` or `plantuml-local`), `pattern` its regular expression.
struct BuiltinPattern {
    std::string_view format;
    std::string_view pattern;
};

/// A built-in library as the core knows it without parsing it.
struct BuiltinLibraryInfo {
    std::string_view name;
    std::string_view version;
    std::string_view description;
    std::span<const BuiltinPattern> plantuml_patterns;
};

/// The built-in libraries, in name order, without parsing any: what lists of them, and the
/// PlantUML importer's includes, need.
[[nodiscard]] std::span<const BuiltinLibraryInfo> builtin_libraries();
/// Whether `name` is a built-in library's, by the table alone (no bundle is parsed).
[[nodiscard]] bool is_builtin_library(std::string_view name);
/// The range a new `import` of library `name` at `version` writes: none (`*`) for a built-in
/// library, which comes with the app, or when the version is unknown; else `^major`.
[[nodiscard]] std::string new_import_range(std::string_view name, std::string_view version);

/// An element kind of a built-in library as the core knows it without parsing the library: its
/// id, and its manifest's `label` and `category` as written there (empty for none; a kind with no
/// label of its own may still inherit one, see builtin_kind_name).
struct BuiltinKindInfo {
    std::string_view id;
    std::string_view label;
    std::string_view category;
};

/// The element kinds of the built-in library `name`, in its manifest's order, without parsing it:
/// what lists every kind of a library need (the apps' Add). Empty for no such library. Read once,
/// from any thread; the views last as long as the process.
[[nodiscard]] std::span<const BuiltinKindInfo> builtin_kind_infos(std::string_view name);

/// The built-in bundles, as JSON (an array of `LibraryBundle`). Parses every library, about 10 ms:
/// for tests. Everything else reads builtin_libraries() and builtin_bundle() for the ones it needs.
[[nodiscard]] const Json& builtin_bundles();

/// The bundle named `name`, or nullptr. Each library is parsed the first time it is asked for,
/// from any thread, so a document that uses none of a library's kinds never pays for it.
[[nodiscard]] const Json* builtin_bundle(std::string_view name);

/// The same bundle, shared, for a LibrarySource; null for no such library.
[[nodiscard]] std::shared_ptr<const Json> builtin_bundle_shared(std::string_view name);

/// Whether the built-in library `name` has been parsed in this process: for tests that check a
/// path reads no library it does not need.
[[nodiscard]] bool builtin_library_parsed(std::string_view name);

/// What a library's manifest `bundle` says the kind (or, with `relationship`, the relationship
/// kind) `id` it renamed is written as now, `${alias}` spelled as `alias`: `b:boundary trigger
/// timer` for bpmn's `intermediate_catch_event_timer` under `b`. Nullopt when it renamed none.
/// With `kind_only`, the kind alone, for a place that takes no facts (a style selector, a view
/// selector, a `kind` declaration): `b:catch`.
std::optional<std::string> renamed_spelling(const Json& bundle, bool relationship,
    std::string_view id, std::string_view alias, bool kind_only = false);

/// What to write in place of a renamed kind `id` where only a kind can be written (`place`: "a
/// style rule", "a kind declaration", "a view selector"): the kind, and, when the old name meant
/// more, that the place cannot say it and what its elements write now. Nullopt when the library
/// renamed none. `b:catch; a style rule takes no facts: its elements are now written b:catch
/// trigger timer, or …`. Where a tag can be written too (`tags`: a style rule, a view selector),
/// an old name that meant a kind and a tag shows both: `person tag "external"`.
std::optional<std::string> renamed_kind_only(const Json& bundle, std::string_view id,
    std::string_view alias, std::string_view place, bool tags = false);

/// Shape ids of a built-in library (empty when there is no such library).
const std::set<std::string, std::less<>>& builtin_shape_ids(std::string_view name);

/// Element kind ids of a built-in library (`uml` has `class`, `bpmn` has `task`); empty when there
/// is no such library.
const std::set<std::string, std::less<>>& builtin_kind_ids(std::string_view name);

/// Whether `id` is an element kind of the built-in library `name` as LibrarySet::has_kind reads
/// it: one of its kinds, or a shape that names the kind it draws. False when there is no such
/// library.
[[nodiscard]] bool builtin_has_kind(std::string_view name, std::string_view id);

/// What a built-in library's element kind is called and whether its elements draw no name unless
/// one is written, read as a document's libraries read them (KindArt's `label`, the id in title
/// case without one, `hide_name`, and `kind_label`, inherited from the library's kinds it is
/// built on); nullopt for no such kind. Add names a new element by it.
struct BuiltinKindName {
    std::string label;
    bool hide_name = false;
    bool kind_label = false; // its label is drawn under the name (kindLabel)
};
/// That name of the kind `id` in the library `name`.
[[nodiscard]] std::optional<BuiltinKindName> builtin_kind_name(
    std::string_view name, std::string_view id);

/// Relationship kind ids of a built-in library (`uml` has `inherits`); empty when there is no
/// such library.
const std::set<std::string, std::less<>>& builtin_relationship_kind_ids(std::string_view name);

/// The name of one entry of a manifest kind's `compartments`: the entry itself when it is a
/// string, else its `name`. Nothing when it has none.
[[nodiscard]] const std::string* compartment_entry_name(const Json& entry);

/// The compartments a built-in library's kind declares, by name, in order (`attribute`, `method`
/// for uml's `class`); empty when it declares none or there is no such kind.
[[nodiscard]] std::vector<std::string> builtin_kind_compartments(
    std::string_view library, std::string_view kind);

/// Where an importer puts a classifier's members for an element of a built-in library's kind: its
/// attributes (or values, or slots) in the first compartment the kind declares that is neither
/// drawn at its corner nor titled (a title says its lines are something else: a component's
/// provided interfaces), and its operations in `method` when the kind declares one, else with the
/// attributes. Read from the manifest, so `uml`'s class gives `attribute` and `method`, an object
/// `slot`, an enumeration `literal` and `method`. Nothing when the kind has no such compartment.
struct MemberCompartments {
    std::string attributes;
    std::string operations;
    /// The kind draws its box of compartments even when they are empty (`keepEmpty`), as UML draws
    /// a classifier: draw.io's class box.
    bool box = false;
};
/// Those compartments of a library's kind.
[[nodiscard]] std::optional<MemberCompartments> builtin_member_compartments(
    std::string_view library, std::string_view kind);

/// The ends a library's relationship kind presets, from its manifest entry's `ends`, source then
/// target; nullopt when it presets none. A fact that does not read is left out (the manifest's
/// check says so).
std::optional<std::pair<RelationshipEnd, RelationshipEnd>> relationship_ends_of(const Json& entry);

/// The ends a built-in library's relationship kind presets (`uml`, `composes`); nullopt when
/// there is no such library or kind, or it presets none.
std::optional<std::pair<RelationshipEnd, RelationshipEnd>> builtin_relationship_ends(
    std::string_view library, std::string_view id);

/// The uml kind a UML keyword names, when UML gives the keyword a kind of its own: for an
/// element, the kind whose library `stereotype` it is (`dataType` is `datatype`, `device` is
/// `device`); for a line, the keyword dependency that writes it (`include` is `includes`). Case is
/// ignored. Nullopt for any other keyword. The lowering warns when a uml element or line carries
/// one as a classifier, and the importers write the kind.
std::optional<std::string_view> uml_keyword_kind(std::string_view keyword, bool line);
/// The keyword a uml relationship kind writes on its line (`includes` writes `include`); empty for
/// the others.
std::string_view uml_line_keyword(std::string_view kind);
/// Whether `kind` (a uml element kind id, `datatype`) is one that uml_keyword_kind names.
bool is_uml_keyword_kind(std::string_view kind);
/// The alias a new `import` of library `name` would rather have, by the name alone: `fc` for
/// `flowchart`, as the docs write it; a draw.io stencil set's name without `drawio-` (`aws4`
/// for `drawio-aws4`), as the draw.io importer writes it too; else default_library_alias. No
/// manifest key says a library's preferred alias yet (a principle 8 exception,
/// docs/dsl-principles.md).
[[nodiscard]] std::string preferred_library_alias(std::string_view name);

/// The `import` that the unknown-kind hint, the apps' Add (native and web) and MCP give library
/// `name` in `model` (a built-in library: no other version is known here): no range
/// (`import "flowchart"`), under its preferred alias, or `fc2`, `fc3`…
/// when an `import` or a declared kind has that name, or an element, a named line (at any depth) or
/// a scenario has it as its last name, which docs/dsl/semantics.md forbids beside an alias.
[[nodiscard]] LibraryUse new_library_use(const Model& model, std::string_view name);
/// The same, with `uses` for the model's library imports: completion leaves out the one being
/// written.
[[nodiscard]] LibraryUse new_library_use(
    const Model& model, std::string_view name, std::span<const LibraryUse> uses);

/// What the shapes and kinds of the built-in libraries a document uses are built on, by the alias
/// the document gives each: `bpmn:task` for `bpmn:usertask`, `container` for `c4:browserapp`,
/// `process` for `fc:merge`. For code that has no resolved LibrarySet (the exporters, the DSL's
/// checks); a LibrarySet's kind_bases answers the same for these libraries and for the others. It
/// knows their closed kinds too (`flowchart`'s `predefined`).
KindBaseResolver builtin_kind_bases(const std::optional<std::vector<LibraryUse>>& uses);

/// The built-in bpmn library's `trigger` value for a BPMN event definition element
/// (`timerEventDefinition` → `timer`, `compensateEventDefinition` → `compensation`), and back.
/// Shared by the BPMN importer and exporter and the error for the retired
/// `prop "bpmn.eventDefinitions"`.
std::optional<std::string_view> bpmn_trigger(std::string_view definition_element);
/// The other way round, from the trigger.
std::optional<std::string_view> bpmn_definition_element(std::string_view trigger);

/// The built-in bpmn library's kind for a BPMN element type (`userTask` → `usertask`, both
/// `dataObjectReference` and `dataObject` → `dataobject`), and the type a kind is written as. A
/// sub-process triggered by an event is a `subProcess` and a bpmn:eventsubprocess, which the
/// type alone does not say.
std::optional<std::string_view> bpmn_kind_for_type(std::string_view type);
/// The other way round, from the kind.
std::optional<std::string_view> bpmn_type_for_kind(std::string_view kind);
/// Those types and kinds, as `{type, kind}` rows.
std::span<const std::pair<std::string_view, std::string_view>> bpmn_kind_types();

/// The `calls` fact for the global task a call activity calls (`globalUserTask` → `usertask`), and
/// back.
std::optional<std::string_view> bpmn_calls_for_global(std::string_view global_element);
/// The other way round, from the fact.
std::optional<std::string_view> bpmn_global_for_calls(std::string_view calls);

/// A choreography activity's `loopType` as the bpmn library's `loop` fact (`Standard` →
/// `standard`), and back.
std::optional<std::string_view> bpmn_loop_for_loop_type(std::string_view loop_type);
/// The other way round, from the fact.
std::optional<std::string_view> bpmn_loop_type_for_loop(std::string_view loop);

/// Whether an attribute of a BPMN element or line of `type` is said by the bpmn library's kind or
/// one of its facts (or its line's): `isInterrupting` on a `startEvent` is the `interrupting`
/// fact, `default` on a gateway the `default` fact of its line. The BPMN importer does not keep
/// such an attribute, the exporter writes it only from the kind and facts, and lowering reports a
/// kept `bpmn.attr.<name>` that is one.
bool bpmn_fact_attribute(std::string_view type, std::string_view attribute);

/// Whether a BPMN type is an activity: a task of any type, a call activity or a sub-process.
bool bpmn_is_activity(std::string_view type);

/// The BPMN type an element of the bpmn library's `kind` (without its alias) is written as: its
/// `bpmn.element` (`element`, which the result may view) when the kind stands for that type, else
/// the kind's own type. The export and lowering read it the same way.
std::optional<std::string_view> bpmn_written_type(std::string_view kind, std::string_view element);

/// The BPMN type an element of a kind from no library is written as (`start` a `startEvent`,
/// `group` a `group`, `pool` a `participant`), by its kind as written: a `task` for any other.
std::string_view bpmn_type_for_generic_kind(std::string_view kind);

/// Whether the BPMN export itself writes an attribute of an item of BPMN `type` (none for a line
/// whose type is not known before export: a plain line or one of a kind from no library). An
/// item's `bpmn.attr.<name>` or `bpmn.<name>` is dropped when the export writes `<name>` itself:
/// - `FromProperty`: from `prop "bpmn.<name>"`, the spelling to write (an id; a pool's
///   processRef, a call activity's calledElement, a data object reference's dataObjectRef, a
///   message flow's messageRef, unless its `message` fact says it);
/// - `Itself`: from the item alone (a name, a boundary event's attachedToRef, a line's ends, a
///   group's categoryValueRef);
/// - `No`: it does not.
/// The export, the BPMN import (which keeps no attribute the export writes `Itself`) and lowering
/// read it the same way.
enum class BpmnExportWrites { No, Itself, FromProperty };
/// How the BPMN export writes `attribute` of an item of BPMN `type`; `line` when it is a line.
BpmnExportWrites bpmn_export_writes(
    std::optional<std::string_view> type, bool line, std::string_view attribute);

/// Whether the export writes a `prop "bpmn.<name>"` that is a ref it reads on some types only
/// (messageRef, calledElement, processRef, dataObjectRef, categoryValueRef, a line's ends) as the
/// attribute of an item of `type`: where bpmn_export_writes says `No`, except an event's
/// messageRef, which is its message definition's.
bool bpmn_ref_is_attribute(std::string_view type, bool line, std::string_view name);

/// Whether an attribute is one of BPMN's own. The import keeps such a one as `prop "bpmn.<name>"`
/// where bpmn_written_back says, or the export reads that key, else as `bpmn.attr.<name>`.
bool bpmn_standard_attribute(std::string_view name);

/// Whether the export writes `prop "bpmn.<name>"` back out as the attribute of an item of `type`
/// (see bpmn_export_writes for `type`): a standard attribute whose key is not retired, that the
/// export does not write itself or read for something else (an event's messageRef is its message
/// definition's, `isExecutable` a pool's process's). There a kept `bpmn.attr.<name>` is a second
/// spelling, which lowering reports.
bool bpmn_written_back(std::optional<std::string_view> type, bool line, std::string_view name);

/// The names, without the `bpmn` prefix, of the properties the bpmn library's kinds and facts
/// replaced (`loopType`, `isDefault`, …). Lowering reports `prop "bpmn.<name>"` as an error that
/// shows the clause to write (`bpmn.condition` only on a line), so the BPMN importer never writes
/// them.
std::span<const std::string_view> bpmn_retired_properties();
/// Whether the name is one of them.
bool is_bpmn_retired_property(std::string_view name);

} // namespace dd::library
