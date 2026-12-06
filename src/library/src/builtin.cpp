#include "diadraw/library/builtin.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <span>
#include <utility>

#include "diadraw/base/text.hpp"

#include "diadraw/model/json.hpp"

namespace dd::library {

namespace {

// The JSON text in pieces, joined at first use.
constexpr const char* kPieces[] = {
#include "builtin_libraries.inc"
};

}  // namespace

const Json& builtin_bundles() {
  static const Json bundles = [] {
    std::string text;
    for (const char* piece : kPieces) text += piece;
    auto parsed = Json::parse(text);
    return parsed ? *parsed : Json::array();
  }();
  return bundles;
}

const Json* builtin_bundle(std::string_view name) {
  for (const auto& b : builtin_bundles().as_array()) {
    const Json* n = b.get("name");
    if (n && n->is_string() && n->as_string() == name) return &b;
  }
  return nullptr;
}

namespace {

using IdsByLibrary = std::map<std::string, std::set<std::string, std::less<>>, std::less<>>;

/// The keys of each built-in library's `member` object (`kinds`, `relationships`, `shapes`), by library;
/// with `keep`, only those of the entries it keeps.
IdsByLibrary member_ids(std::string_view member, bool (*keep)(const Json& entry) = nullptr) {
  IdsByLibrary out;
  const Json& bundles = builtin_bundles();
  if (bundles.is_array())
    for (const Json& b : bundles.as_array()) {
      const Json* lib_name = b.get("name");
      const Json* entries = b.get(member);
      if (!lib_name || !lib_name->is_string() || !entries || !entries->is_object()) continue;
      auto& ids = out[lib_name->as_string()];
      for (const auto& [id, entry] : entries->as_object())
        if (!keep || keep(entry)) ids.insert(id);
    }
  return out;
}

/// Whether a manifest's kind is `closed: true`.
bool closed_kind(const Json& kind) {
  const Json* closed = kind.is_object() ? kind.get("closed") : nullptr;
  return closed && closed->is_bool() && closed->as_bool();
}

const std::set<std::string, std::less<>>& ids_of(const IdsByLibrary& all, std::string_view name) {
  static const std::set<std::string, std::less<>> none;
  auto it = all.find(name);
  return it == all.end() ? none : it->second;
}

}  // namespace

const std::set<std::string, std::less<>>& builtin_kind_ids(std::string_view name) {
  // Built once, for every built-in library, so that lookups from any thread only read.
  static const IdsByLibrary all = member_ids("kinds");
  return ids_of(all, name);
}

std::optional<std::pair<RelationshipEnd, RelationshipEnd>> relationship_ends_of(const Json& entry) {
  const Json* ends = entry.is_object() ? entry.get("ends") : nullptr;
  if (!ends || !ends->is_object()) return std::nullopt;
  std::pair<RelationshipEnd, RelationshipEnd> out;
  for (const auto& [side, end] : {std::pair{"source", &out.first}, std::pair{"target", &out.second}})
    if (const Json* j = ends->get(side))
      if (auto read = relationship_end_from_json(*j)) *end = std::move(*read);
  return out;
}

std::optional<std::pair<RelationshipEnd, RelationshipEnd>> builtin_relationship_ends(std::string_view library,
                                                                                     std::string_view id) {
  const Json* bundle = builtin_bundle(library);
  const Json* kinds = bundle ? bundle->get("relationships") : nullptr;
  const Json* entry = kinds && kinds->is_object() ? kinds->get(id) : nullptr;
  return entry ? relationship_ends_of(*entry) : std::nullopt;
}

const std::set<std::string, std::less<>>& builtin_relationship_kind_ids(std::string_view name) {
  static const IdsByLibrary all = member_ids("relationships");
  return ids_of(all, name);
}

const std::set<std::string, std::less<>>& builtin_shape_ids(std::string_view name) {
  // Built once (a magic static), so any thread may read it.
  static const IdsByLibrary all = member_ids("shapes");
  return ids_of(all, name);
}

namespace {

/// A built-in library's shapes that name a kind, and its kinds built on another, each with that
/// kind: `alias.`-less, and marked when it is the library's own kind (`task`) rather than a
/// built-in one (`person`).
struct ShapeKind {
  std::string kind;
  bool own = false;
};
const std::map<std::string, ShapeKind, std::less<>>& builtin_shape_kinds(std::string_view name) {
  // Built once, for every built-in library, so that lookups from any thread only read.
  static const auto all = [] {
    std::map<std::string, std::map<std::string, ShapeKind, std::less<>>, std::less<>> out;
    const Json& bundles = builtin_bundles();
    if (bundles.is_array())
      for (const Json& b : bundles.as_array()) {
        const Json* lib_name = b.get("name");
        const Json* shapes = b.get("shapes");
        if (!lib_name || !lib_name->is_string()) continue;
        const Json* kinds = b.get("kinds");
        auto& into = out[lib_name->as_string()];
        if (shapes && shapes->is_object())
          for (const auto& [id, shape] : shapes->as_object()) {
            const Json* kind = shape.is_object() ? shape.get("kind") : nullptr;
            if (!kind || !kind->is_string() || kind->as_string().empty()) continue;
            const bool own = kinds && kinds->is_object() && kinds->get(kind->as_string());
            into.emplace(id, ShapeKind{kind->as_string(), own});
          }
        // A kind built on another (`merge` on `process`, `tape` on the library's `data`).
        if (kinds && kinds->is_object())
          for (const auto& [id, k] : kinds->as_object()) {
            const Json* kind = k.is_object() ? k.get("kind") : nullptr;
            if (!kind || !kind->is_string() || kind->as_string().empty() || kind->as_string() == id) continue;
            const bool own = kinds->get(kind->as_string()) != nullptr;
            into.emplace(id, ShapeKind{kind->as_string(), own});
          }
      }
    return out;
  }();
  static const std::map<std::string, ShapeKind, std::less<>> none;
  auto it = all.find(name);
  return it == all.end() ? none : it->second;
}

/// The kinds of each built-in library whose manifest marks them `closed`, by library.
const std::set<std::string, std::less<>>& builtin_closed_kinds(std::string_view name) {
  // Built once, for every built-in library, so that lookups from any thread only read.
  static const IdsByLibrary all = member_ids("kinds", closed_kind);
  return ids_of(all, name);
}

}  // namespace

const std::string* compartment_entry_name(const Json& entry) {
  const Json* name = entry.is_object() ? entry.get("name") : &entry;
  return name && name->is_string() ? &name->as_string() : nullptr;
}

std::vector<std::string> builtin_kind_compartments(std::string_view library, std::string_view kind) {
  std::vector<std::string> out;
  const Json* bundle = builtin_bundle(library);
  const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
  const Json* k = kinds && kinds->is_object() ? kinds->get(kind) : nullptr;
  const Json* list = k && k->is_object() ? k->get("compartments") : nullptr;
  if (list && list->is_array())
    for (const Json& entry : list->as_array())
      if (const std::string* name = compartment_entry_name(entry)) out.push_back(*name);
  return out;
}

std::optional<MemberCompartments> builtin_member_compartments(std::string_view library, std::string_view kind) {
  const Json* bundle = builtin_bundle(library);
  const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
  const Json* k = kinds && kinds->is_object() ? kinds->get(kind) : nullptr;
  const Json* list = k && k->is_object() ? k->get("compartments") : nullptr;
  if (!list || !list->is_array()) return std::nullopt;
  std::optional<MemberCompartments> out;
  bool method = false, box = false;
  for (const Json& entry : list->as_array()) {
    const std::string* name = compartment_entry_name(entry);
    if (!name) continue;
    if (*name == "method") method = true;
    if (const Json* keep = entry.is_object() ? entry.get("keepEmpty") : nullptr; keep && keep->is_bool() && keep->as_bool())
      box = true;
    const Json* placement = entry.is_object() ? entry.get("placement") : nullptr;
    const bool corner = placement && placement->is_string() && placement->as_string() == "corner";
    if (!out && !corner) out = MemberCompartments{*name, *name};
  }
  if (out && method) out->operations = "method";
  if (out) out->box = box;
  return out;
}

KindBaseResolver builtin_kind_bases(const std::optional<std::vector<LibraryUse>>& uses) {
  if (!uses || uses->empty()) return {};
  // Only when some library used has a closed kind, so views of the others skip the walk.
  const bool any_closed =
      std::any_of(uses->begin(), uses->end(), [](const LibraryUse& u) { return !builtin_closed_kinds(u.name).empty(); });
  KindBaseResolver::Closed closed;
  if (any_closed) closed = [uses = *uses](const std::string& ref) {
    auto dot = ref.find('.');
    if (dot == std::string::npos) return false;
    std::string_view alias(ref.data(), dot);
    for (const auto& use : uses)
      if (use.alias == alias) return builtin_closed_kinds(use.name).contains(std::string_view(ref).substr(dot + 1));
    return false;
  };
  return {[uses = *uses](const std::string& ref) -> std::optional<std::string> {
    auto dot = ref.find('.');
    if (dot == std::string::npos) return std::nullopt;
    std::string_view alias(ref.data(), dot);
    for (const auto& use : uses) {
      if (use.alias != alias) continue;
      const auto& shapes = builtin_shape_kinds(use.name);
      auto it = shapes.find(std::string_view(ref).substr(dot + 1));
      if (it == shapes.end()) return std::nullopt;
      return it->second.own ? use.alias + "." + it->second.kind : it->second.kind;
    }
    return std::nullopt;
  }, std::move(closed)};
}

namespace {

/// The uml relationship kinds that write a keyword on their line, each with its keyword.
constexpr std::array<std::pair<std::string_view, std::string_view>, 10> kUmlLineKeywords{{
    {"substitutes", "substitute"},
    {"binds", "bind"},
    {"imports", "import"},
    {"merges", "merge"},
    {"applies", "apply"},
    {"deploys", "deploy"},
    {"manifests", "manifest"},
    {"flows", "flow"},
    {"extends", "extend"},
    {"includes", "include"},
}};

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = ascii_lower(c);
  return out;
}

}  // namespace

std::string_view uml_line_keyword(std::string_view kind) {
  for (const auto& [k, keyword] : kUmlLineKeywords)
    if (k == kind) return keyword;
  return {};
}

namespace {

/// The uml element keywords, by their lower case (dataType, device, profile …): the uml
/// library's `stereotype`s. Built once, so any thread may read it.
const std::map<std::string, std::string, std::less<>>& uml_element_keywords() {
  static const std::map<std::string, std::string, std::less<>> kElements = [] {
    std::map<std::string, std::string, std::less<>> out;
    const Json* uml = builtin_bundle("uml");
    const Json* kinds = uml ? uml->get("kinds") : nullptr;
    if (kinds && kinds->is_object())
      for (const auto& [id, kind] : kinds->as_object())
        if (const Json* st = kind.get("stereotype"); st && st->is_string())
          out.emplace(lower(st->as_string()), id);
    return out;
  }();
  return kElements;
}

}  // namespace

std::optional<std::string_view> uml_keyword_kind(std::string_view keyword, bool line) {
  const std::string word = lower(keyword);
  if (line) {
    for (const auto& [kind, k] : kUmlLineKeywords)
      if (k == word) return kind;
    return std::nullopt;
  }
  const auto& elements = uml_element_keywords();
  auto it = elements.find(word);
  if (it == elements.end()) return std::nullopt;
  return std::string_view(it->second);
}

bool is_uml_keyword_kind(std::string_view kind) {
  const auto& elements = uml_element_keywords();
  return std::any_of(elements.begin(), elements.end(), [&](const auto& e) { return e.second == kind; });
}

std::optional<std::string> renamed_spelling(const Json& bundle, bool relationship, std::string_view id,
                                            std::string_view alias, bool kind_only) {
  const Json* renamed = bundle.get("renamed");
  const Json* group = renamed ? renamed->get(relationship ? "relationships" : "kinds") : nullptr;
  const Json* now = group ? group->get(std::string(id)) : nullptr;
  if (!now || !now->is_string()) return std::nullopt;
  constexpr std::string_view kAlias = "${alias}";
  std::string_view text = now->as_string();
  // The kind is the text up to the first space: `${alias}.catch trigger timer, or …`.
  if (kind_only) {
    text = text.substr(0, text.find(' '));
    if (text.ends_with(',')) text.remove_suffix(1);
  }
  std::string out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size();) {
    if (text.compare(i, kAlias.size(), kAlias) == 0) {
      out += alias;
      i += kAlias.size();
    } else {
      out += text[i++];
    }
  }
  return out;
}

std::optional<std::string> renamed_kind_only(const Json& bundle, std::string_view id, std::string_view alias,
                                             std::string_view place) {
  auto kind = renamed_spelling(bundle, false, id, alias, true);
  if (!kind) return std::nullopt;
  auto full = renamed_spelling(bundle, false, id, alias, false);
  if (!full || *full == *kind) return kind;
  return *kind + "; " + std::string(place) + " takes no facts: its elements are now written " + *full;
}

namespace {
// In BPMN's order (Table 10.93).
constexpr std::pair<std::string_view, std::string_view> kBpmnTriggers[] = {
    {"messageEventDefinition", "message"},         {"timerEventDefinition", "timer"},
    {"errorEventDefinition", "error"},             {"escalationEventDefinition", "escalation"},
    {"cancelEventDefinition", "cancel"},           {"compensateEventDefinition", "compensation"},
    {"conditionalEventDefinition", "conditional"}, {"linkEventDefinition", "link"},
    {"signalEventDefinition", "signal"},           {"terminateEventDefinition", "terminate"}};

// BPMN element types and the bpmn kinds they are, in BPMN's order. The first row for a kind is
// the type it is written as.
constexpr std::pair<std::string_view, std::string_view> kBpmnKindTypes[] = {
    {"task", "task"},
    {"userTask", "usertask"},
    {"serviceTask", "servicetask"},
    {"sendTask", "sendtask"},
    {"receiveTask", "receivetask"},
    {"manualTask", "manualtask"},
    {"businessRuleTask", "businessruletask"},
    {"scriptTask", "scripttask"},
    {"subProcess", "subprocess"},
    {"transaction", "transaction"},
    {"adHocSubProcess", "adhocsubprocess"},
    {"subProcess", "eventsubprocess"},
    {"callActivity", "callactivity"},
    {"startEvent", "start"},
    {"intermediateCatchEvent", "catch"},
    {"intermediateThrowEvent", "throw"},
    {"implicitThrowEvent", "throw"},
    {"boundaryEvent", "boundary"},
    {"endEvent", "end"},
    {"exclusiveGateway", "exclusive"},
    {"inclusiveGateway", "inclusive"},
    {"parallelGateway", "parallel"},
    {"complexGateway", "complex"},
    {"eventBasedGateway", "eventbased"},
    {"dataObjectReference", "dataobject"},
    {"dataObject", "dataobject"},
    {"dataInput", "datainput"},
    {"dataOutput", "dataoutput"},
    {"dataStoreReference", "datastore"},
    {"dataStore", "datastore"},
    {"message", "message"},
    {"textAnnotation", "annotation"},
    {"group", "group"},
    {"participant", "pool"},
    {"lane", "lane"},
    {"choreographyTask", "choreographytask"},
    {"subChoreography", "subchoreography"},
    {"callChoreography", "callchoreography"},
    {"conversation", "conversation"},
    {"subConversation", "subconversation"},
    {"callConversation", "callconversation"},
};

// A choreography activity's loopType and the `loop` fact it is.
constexpr std::pair<std::string_view, std::string_view> kBpmnLoopTypes[] = {
    {"Standard", "standard"}, {"MultiInstanceParallel", "parallel"}, {"MultiInstanceSequential", "sequential"}};

// The names after `bpmn.` of the properties the bpmn library's kinds and facts replaced.
constexpr std::string_view kBpmnRetiredProperties[] = {
    "associationDirection", "cancelActivity",           "condition",      "default",        "eventDefinitions",
    "eventGatewayType",     "initiatingParticipantRef", "instantiate",    "isCollection",   "isDefault",
    "isForCompensation",    "isInterrupting",           "loop",           "loopType",       "parallelMultiple",
    "triggeredByEvent",     "type"};

// The global tasks a call activity may call, and the `calls` fact each is; a call activity that
// calls a process says `calls process`, the fact's default.
constexpr std::pair<std::string_view, std::string_view> kBpmnGlobalTasks[] = {
    {"globalTask", "task"},
    {"globalUserTask", "usertask"},
    {"globalManualTask", "manualtask"},
    {"globalScriptTask", "scripttask"},
    {"globalBusinessRuleTask", "businessruletask"}};

using Pairs = std::span<const std::pair<std::string_view, std::string_view>>;
std::optional<std::string_view> second_of(Pairs table, std::string_view first) {
  for (const auto& [a, b] : table)
    if (a == first) return b;
  return std::nullopt;
}
std::optional<std::string_view> first_of(Pairs table, std::string_view second) {
  for (const auto& [a, b] : table)
    if (b == second) return a;
  return std::nullopt;
}

// The attributes that name another BPMN item, which the export reads on some types only.
constexpr std::string_view kBpmnRefs[] = {"processRef",       "calledElement", "dataObjectRef", "messageRef",
                                          "categoryValueRef", "sourceRef",     "targetRef"};
bool is_bpmn_ref(std::string_view name) {
  return std::ranges::find(kBpmnRefs, name) != std::ranges::end(kBpmnRefs);
}

}  // namespace

std::optional<std::string_view> bpmn_trigger(std::string_view definition_element) {
  return second_of(kBpmnTriggers, definition_element);
}
std::optional<std::string_view> bpmn_definition_element(std::string_view trigger) {
  return first_of(kBpmnTriggers, trigger);
}
std::optional<std::string_view> bpmn_kind_for_type(std::string_view type) { return second_of(kBpmnKindTypes, type); }
std::optional<std::string_view> bpmn_type_for_kind(std::string_view kind) { return first_of(kBpmnKindTypes, kind); }
std::span<const std::pair<std::string_view, std::string_view>> bpmn_kind_types() { return kBpmnKindTypes; }
std::optional<std::string_view> bpmn_loop_for_loop_type(std::string_view loop_type) {
  return second_of(kBpmnLoopTypes, loop_type);
}
std::optional<std::string_view> bpmn_loop_type_for_loop(std::string_view loop) {
  return first_of(kBpmnLoopTypes, loop);
}
std::optional<std::string_view> bpmn_calls_for_global(std::string_view global_element) {
  return second_of(kBpmnGlobalTasks, global_element);
}
std::optional<std::string_view> bpmn_global_for_calls(std::string_view calls) {
  return first_of(kBpmnGlobalTasks, calls);
}
bool bpmn_is_activity(std::string_view type) {
  constexpr std::string_view kActivities[] = {"task",          "userTask",        "serviceTask", "sendTask",
                                              "receiveTask",   "manualTask",      "businessRuleTask",
                                              "scriptTask",    "callActivity",    "subProcess",
                                              "transaction",   "adHocSubProcess"};
  return std::ranges::find(kActivities, type) != std::ranges::end(kActivities);
}

std::optional<std::string_view> bpmn_written_type(std::string_view kind, std::string_view element) {
  // `element` when it is one of the types the kind stands for (a row of the table), else the kind's.
  if (!element.empty() &&
      std::ranges::find(kBpmnKindTypes, std::pair{element, kind}) != std::ranges::end(kBpmnKindTypes))
    return element;
  return bpmn_type_for_kind(kind);
}

std::string_view bpmn_type_for_generic_kind(std::string_view k) {
  if (k == "event" || k == "start") return "startEvent";
  if (k == "end") return "endEvent";
  if (k == "gateway" || k == "decision") return "exclusiveGateway";
  if (k == "subprocess") return "subProcess";
  if (k == "pool") return "participant";
  if (k == "lane") return "lane";
  if (k == "data") return "dataObjectReference";
  if (k == "database") return "dataStoreReference";
  if (k == "annotation" || k == "note") return "textAnnotation";
  if (k == "group") return "group";
  return "task";
}

BpmnExportWrites bpmn_export_writes(std::optional<std::string_view> type, bool line, std::string_view attribute) {
  const std::string_view k = attribute;
  if (k == "id") return BpmnExportWrites::FromProperty;
  if (k == "name" || k == "attachedToRef") return BpmnExportWrites::Itself;
  if (k == "sourceRef" || k == "targetRef") return line ? BpmnExportWrites::Itself : BpmnExportWrites::No;
  if (!type) return BpmnExportWrites::No;
  const std::string_view t = *type;
  if ((k == "processRef" && t == "participant") || (k == "calledElement" && t == "callActivity") ||
      (k == "dataObjectRef" && t == "dataObjectReference") || (k == "messageRef" && t == "messageFlow"))
    return BpmnExportWrites::FromProperty;
  if (k == "categoryValueRef" && t == "group") return BpmnExportWrites::Itself;
  return BpmnExportWrites::No;
}

bool bpmn_ref_is_attribute(std::string_view type, bool line, std::string_view name) {
  if (!is_bpmn_ref(name)) return false;
  if (name == "messageRef" && type.ends_with("Event")) return false;
  return bpmn_export_writes(type, line, name) == BpmnExportWrites::No;
}

bool bpmn_standard_attribute(std::string_view name) {
  constexpr std::string_view kStandard[] = {
      "id",                "name",
      "sourceRef",         "targetRef",
      "cancelActivity",    "isInterrupting",
      "parallelMultiple",  "isForCompensation",
      "startQuantity",     "completionQuantity",
      "default",           "gatewayDirection",
      "instantiate",       "eventGatewayType",
      "triggeredByEvent",  "processRef",
      "isExecutable",      "isClosed",
      "processType",       "calledElement",
      "implementation",    "scriptFormat",
      "messageRef",        "dataObjectRef",
      "dataStoreRef",      "itemSubjectRef",
      "isCollection",      "categoryValueRef",
      "associationDirection", "textFormat",
      "method",            "ordering",
      "cancelRemainingInstances", "isImmediate",
      "operationRef",      "initiatingParticipantRef",
      "loopType"};
  return std::ranges::find(kStandard, name) != std::ranges::end(kStandard);
}

bool bpmn_written_back(std::optional<std::string_view> type, bool line, std::string_view name) {
  if (!bpmn_standard_attribute(name) || is_bpmn_retired_property(name) || name == "isExecutable") return false;
  if (bpmn_export_writes(type, line, name) != BpmnExportWrites::No) return false;
  // An unknown line type reads a ref, or writes it back.
  return !type || !is_bpmn_ref(name) || bpmn_ref_is_attribute(*type, line, name);
}

bool bpmn_fact_attribute(std::string_view type, std::string_view attribute) {
  const std::string_view k = attribute;
  if (k == "parallelMultiple") return type.ends_with("Event");
  if (k == "isInterrupting") return type == "startEvent";
  if (k == "cancelActivity") return type == "boundaryEvent";
  if (k == "isForCompensation") return bpmn_is_activity(type);
  // An activity's or a gateway's default flow is the line's `default true`.
  if (k == "default") return bpmn_is_activity(type) || type.ends_with("Gateway");
  if (k == "triggeredByEvent") return type == "subProcess";
  if (k == "initiatingParticipantRef" || k == "loopType")
    return type == "choreographyTask" || type == "subChoreography" || type == "callChoreography";
  if (k == "instantiate") return type == "eventBasedGateway" || type == "receiveTask";
  if (k == "eventGatewayType") return type == "eventBasedGateway";
  if (k == "isCollection") return type == "dataObject" || type == "dataInput" || type == "dataOutput";
  if (k == "associationDirection") return type == "association";
  return false;
}
std::span<const std::string_view> bpmn_retired_properties() { return kBpmnRetiredProperties; }
bool is_bpmn_retired_property(std::string_view name) {
  return std::ranges::find(kBpmnRetiredProperties, name) != std::ranges::end(kBpmnRetiredProperties);
}

std::string preferred_library_alias(std::string_view name) {
  if (name == "flowchart") return "fc";
  // A draw.io stencil set is named without its prefix, as the draw.io importer names it.
  constexpr std::string_view kDrawio = "drawio-";
  if (name.starts_with(kDrawio) && name.size() > kDrawio.size()) return default_library_alias(name.substr(kDrawio.size()));
  return default_library_alias(name);
}

LibraryUse new_library_use(const Model& model, std::string_view name) {
  const auto taken = [&](std::string_view alias) {
    if (model.libraries && std::ranges::any_of(*model.libraries, [&](const auto& u) { return u.alias == alias; }))
      return true;
    if (find_kind(model.kinds, alias)) return true;
    const auto named = [&](const auto& map) {
      return std::ranges::any_of(map, [&](const auto& v) { return last_name(v.id) == alias; });
    };
    // A named line's id is its name; an id from its ends (`a->b`) names nothing.
    return named(model.elements) || named(model.scenarios) || model.relationships.contains(alias);
  };
  const std::string base = preferred_library_alias(name);
  std::string alias = base;
  for (int n = 2; taken(alias); ++n) alias = base + std::to_string(n);
  std::string range = "*";
  if (const Json* bundle = builtin_bundle(name))
    if (const Json* version = bundle->get("version"); version && version->is_string()) {
      const std::string& v = version->as_string();
      range = "^" + v.substr(0, v.find('.'));
    }
  return LibraryUse{std::string(name), std::move(range), std::move(alias)};
}

}  // namespace dd::library
