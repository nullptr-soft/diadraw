// Port of packages/language-server/src/features.ts.

#include "diadraw/lsp/features.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <span>
#include <string_view>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::lsp {

using js::Regex;

namespace {

const std::vector<std::string>& kKinds = dd::builtin_kinds();
// The completion word lists from here to kRelationshipStyleKeys are one entry per line, in byte
// (ASCII) order, so that pull requests adding different words do not touch the same lines. The
// server sends no sortText; VS Code and CodeMirror sort completions themselves.
const std::vector<std::string> kShapes{
    "circle",
    "cylinder",
    "decision",
    "hexagon",
    "note",
    "person",
    "queue",
    "stadium",
};
const std::vector<std::string> kAlgorithms(std::begin(dd::kLayoutAlgorithms), std::end(dd::kLayoutAlgorithms));
const std::vector<std::string> kDirections{
    "down",
    "left",
    "right",
    "up",
};
const std::vector<std::string> kModelKeywords{
    "group",
};
const std::vector<std::string> kPropertyKeywords{
    "classifier",
    "description",
    "in",
    "on",
    "prop",
    "shape",
    "style",
    "tag",
};
// A line's clauses: no description, shape, compartments or `on`, and its ends and groups.
const std::vector<std::string> kLineKeywords{
    "classifier",
    "in",
    "prop",
    "source",
    "style",
    "tag",
    "target",
};
// What an end clause (`source "order" …`) says about its end.
const std::vector<std::string> kEndFacts{
    "composite",
    "multiplicity",
    "navigable",
    "not navigable",
    "owned",
    "qualifier",
    "shared",
};
const std::vector<std::string> kViewKeywords{
    "align",
    "autonumber",
    "box",
    "connector",
    "exclude",
    "include",
    "layout",
    "legend",
    "notation",
    "note",
    "order",
    "pin",
    "rotate",
    "route",
    "size",
    "text",
    "theme",
};
// What starts a step of a scenario, besides a message.
const std::vector<std::string> kStepKeywords{
    "activate",
    "alt",
    "assert",
    "break",
    "consider",
    "continuation",
    "coregion",
    "critical",
    "deactivate",
    "delay",
    "destroy",
    "divider",
    "duration",
    "group",
    "ignore",
    "invariant",
    "loop",
    "neg",
    "note",
    "opt",
    "par",
    "ref",
    "seq",
    "strict",
    "time",
};
const std::vector<std::string> kTopKeywords{
    "kind",
    "model",
    "style",
    "theme",
    "use",
    "view",
};
// The keys completion offers in an element's style block: the common ones. dd::element_style_keys()
// also lists the keys that imports and notations set (`lineFontStyles`, `tabWidth`, …), too many to
// offer; this list is dd::decoration_style_keys(), `double`, `fontFamily` and a port's `side`.
const std::vector<std::string> kElementStyleKeys{
    "align",
    "bold",
    "dashPattern",
    "dashed",
    "double",
    "fill",
    "fontColor",
    "fontFamily",
    "fontSize",
    "fontStyle",
    "italic",
    "opacity",
    "rounded",
    "side",
    "stroke",
    "strokeWidth",
    "verticalAlign",
};
const std::vector<std::string> kRelationshipStyleKeys{
    "curved",
    "dashPattern",
    "dashed",
    "double",
    "edgeStyle",
    "endArrow",
    "endFill",
    "fontColor",
    "fontFamily",
    "fontSize",
    "rounded",
    "startArrow",
    "startFill",
    "stroke",
    "strokeWidth",
};

constexpr auto kEnds = std::to_array<std::string_view>({
    "classic",    "block",     "open",        "async",  "openAsync",   "doubleBlock",  "diamond",
    "oval",       "box",       "circlePlus",  "halfCircle", "baseDash", "dash",        "cross",
    "ERone",      "ERmandOne", "ERzeroToOne", "ERmany", "ERoneToMany", "ERzeroToMany", "none"});
constexpr auto kEdgeStyles = std::to_array<std::string_view>({"orthogonalEdgeStyle"});
constexpr auto kAligns = std::to_array<std::string_view>({"left", "center", "right"});
constexpr auto kVerticalAligns = std::to_array<std::string_view>({"top", "middle", "bottom"});
constexpr auto kSides = std::to_array<std::string_view>({"north", "south", "east", "west"});
constexpr auto kBooleans = std::to_array<std::string_view>({"true", "false"});

/// Values a style key takes, when it takes a fixed set; none when it takes any value.
std::span<const std::string_view> style_values(std::string_view key) {
  if (key == "startArrow" || key == "endArrow") return kEnds;
  if (key == "edgeStyle") return kEdgeStyles;
  if (key == "align") return kAligns;
  if (key == "verticalAlign") return kVerticalAligns;
  if (key == "side") return kSides;
  if (key == "dashed" || key == "rounded" || key == "bold" || key == "italic" || key == "startFill" ||
      key == "endFill" || key == "double" || key == "curved")
    return kBooleans;
  return {};
}

/// Shapes listed one by one only up to this many; past it, `alias.` completes first.
constexpr std::size_t kMaxShapes = 400;

template <class Words>
std::vector<Completion> words(const Words& list, const char* kind) {
  std::vector<Completion> out;
  out.reserve(std::size(list));
  for (const auto& w : list) out.push_back({std::string(w), kind, std::nullopt, std::nullopt});
  return out;
}

std::vector<Completion> words(const std::vector<std::string>& list, const char* kind) {
  return words<std::vector<std::string>>(list, kind);
}

bool is_ref_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
}

/// Element ids enclosing an offset, innermost last (the scope a reference resolves in).
std::vector<std::string> scope_at(const dsl::ParseResult& result, std::size_t offset) {
  for (const auto& view : result.model.views) {
    auto it = result.source_map.views.find(view.id);
    if (it == result.source_map.views.end()) continue;
    const auto& body = it->second.body;
    if (body.from < offset && offset < body.to) {
      if (view.scope) return {*view.scope};
      break;
    }
  }
  std::vector<std::string> enclosing;
  for (const auto& e : result.model.elements) {
    auto it = result.source_map.elements.find(e.id);
    if (it == result.source_map.elements.end() || !it->second.body) continue;
    if (it->second.body->from < offset && offset < it->second.body->to) enclosing.push_back(e.id);
  }
  std::stable_sort(enclosing.begin(), enclosing.end(),
                   [](const std::string& a, const std::string& b) { return a.size() < b.size(); });
  return enclosing;
}

std::vector<Completion> library_shapes(const LibraryContext& lib, const std::optional<std::string>& alias) {
  std::vector<Completion> out;
  for (const auto& p : lib.set.palette())
    if ((p.type == "shape" || p.type == "composite") && (!alias || p.alias == *alias))
      out.push_back({p.ref, "value", p.label + " — " + p.library, std::nullopt});
  return out;
}

/// The element kinds the libraries add, as `alias:kind`.
std::vector<Completion> library_kinds(const LibraryContext& lib, const std::optional<std::string>& alias) {
  std::vector<Completion> out;
  for (const auto& p : library::LibrarySet::kind_items(lib.set.palette()))
    if (!alias || p.alias == *alias)
      out.push_back({p.ref, "kind", p.label + " — " + p.library + (p.description ? " — " + *p.description : ""),
                     std::nullopt});
  return out;
}

/// A fragment as an LSP snippet: each parameter becomes a placeholder with its default.
std::string fragment_snippet(const LibraryContext& lib, const std::string& alias, const std::string& id) {
  const Json* f = lib.set.fragment(alias, id);
  std::vector<std::pair<std::string, std::string>> params;  // name, default
  if (const Json* ps = f ? f->get("params") : nullptr; ps && ps->is_array())
    for (const auto& p : ps->as_array()) {
      const Json* name = p.get("name");
      const Json* def = p.get("default");
      std::string n = name && name->is_string() ? name->as_string() : "";
      params.emplace_back(n, def && def->is_string() ? def->as_string() : n);
    }
  const Json* text = f ? f->get("text") : nullptr;
  static const Regex kDollar("\\$", "g");
  static const Regex kPlaceholder("\\\\\\$\\{(\\w+)\\}", "g");
  std::string escaped = kDollar.replace(text && text->is_string() ? text->as_string() : "", "\\$$", true);
  return kPlaceholder.replace(
      escaped,
      [&](const js::Match& m) -> std::string {
        std::string name = m.str(1);
        if (name == "alias") return alias;
        for (std::size_t i = 0; i < params.size(); ++i)
          if (params[i].first == name) return "${" + std::to_string(i + 1) + ":" + params[i].second + "}";
        return m.str(0);
      },
      true);
}

}  // namespace

std::vector<Symbol> document_symbols(const dsl::ParseResult& result) {
  const Model& model = result.model;
  std::vector<Symbol> roots;
  // Elements nest under their parents; parents come first in the model.
  std::map<std::string, std::vector<std::size_t>, std::less<>> path;  // id → indexes into the tree
  auto at = [&](const std::vector<std::size_t>& p) -> Symbol& {
    Symbol* s = &roots[p[0]];
    for (std::size_t i = 1; i < p.size(); ++i) s = &s->children[p[i]];
    return *s;
  };
  for (const auto& el : model.elements) {
    auto it = result.source_map.elements.find(el.id);
    if (it == result.source_map.elements.end()) continue;
    Symbol sym{el.name, el.kind + " " + el.id, "element", it->second.decl, it->second.name, {}};
    std::vector<std::size_t> parent_path;
    if (el.parent)
      if (auto p = path.find(*el.parent); p != path.end()) parent_path = p->second;
    if (!parent_path.empty()) {
      auto& siblings = at(parent_path).children;
      siblings.push_back(std::move(sym));
      parent_path.push_back(siblings.size() - 1);
      path[el.id] = parent_path;
    } else {
      roots.push_back(std::move(sym));
      path[el.id] = {roots.size() - 1};
    }
  }
  std::vector<Symbol> symbols;
  if (result.source_map.model) {
    symbols.push_back({"model", "", "model", *result.source_map.model, *result.source_map.model, std::move(roots)});
  } else {
    symbols = std::move(roots);
  }
  for (const auto& scenario : model.scenarios) {
    auto it = result.source_map.scenarios.find(scenario.id);
    if (it == result.source_map.scenarios.end()) continue;
    symbols.push_back({"scenario " + scenario.id, scenario.name, "scenario", it->second.decl, it->second.name, {}});
  }
  for (const auto& view : model.views) {
    auto it = result.source_map.views.find(view.id);
    if (it == result.source_map.views.end()) continue;
    const std::optional<std::string>& of = view.scenario ? view.scenario : view.scope;
    symbols.push_back({"view " + view.id, of ? "of " + *of : "", "view", it->second.decl, it->second.decl, {}});
  }
  return symbols;
}

std::optional<Reference> reference_at(std::string_view text, std::size_t offset) {
  std::size_t from = std::min(offset, text.size());
  std::size_t to = from;
  // A library's name (`uml:class`) is read whole, and it names no element.
  auto in_name = [](char c) { return is_ref_char(c) || c == ':'; };
  while (from > 0 && in_name(text[from - 1])) --from;
  while (to < text.size() && in_name(text[to])) ++to;
  while (from < to && (text[from] == '.' || text[from] == ':')) ++from;
  while (to > from && (text[to - 1] == '.' || text[to - 1] == ':')) --to;
  std::string_view ref = text.substr(from, to - from);
  if (ref.find(':') != std::string_view::npos) return std::nullopt;
  if (ref.empty()) return std::nullopt;
  char c = ref.front();
  if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')) return std::nullopt;
  return Reference{std::string(ref), {static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(to)}};
}

const Element* resolve_reference(const dsl::ParseResult& result, const std::string& ref, std::size_t offset) {
  auto scope = scope_at(result, offset);
  std::vector<std::string> parts;
  if (!scope.empty()) {
    std::string s = scope.back();
    std::size_t start = 0;
    for (std::size_t i = 0; i <= s.size(); ++i)
      if (i == s.size() || s[i] == '.') {
        parts.push_back(s.substr(start, i - start));
        start = i + 1;
      }
  }
  // A reference past an element: resolve the element. As in the TypeScript (`ref.slice(0, ref.lastIndexOf('.'))`),
  // a name without a dot loses its last character and is tried again (a quirk kept for parity).
  // The TypeScript recurses; this loops, since a long word (an embedded image) would overflow the
  // stack.
  for (std::string current = ref; !current.empty();) {
    for (std::size_t i = parts.size() + 1; i-- > 0;) {
      std::string id;
      for (std::size_t k = 0; k < i; ++k) id += parts[k] + ".";
      id += current;
      if (const Element* el = result.model.elements.find(id)) return el;
    }
    auto dot = current.rfind('.');
    current.resize(dot == std::string::npos ? current.size() - 1 : dot);
  }
  return nullptr;
}

namespace {

/// The scenario a whole name refers to, from the element scope at `offset` outwards (a scenario
/// is named whole: `view v of shop.buy`, or `buy` from inside `shop`).
const Scenario* scenario_reference(const dsl::ParseResult& result, const std::string& ref, std::size_t offset) {
  if (result.model.scenarios.empty()) return nullptr;
  auto scope = scope_at(result, offset);
  std::string prefix = scope.empty() ? std::string() : scope.back();
  // One walk outwards, as Lowering::resolve does: at each scope an element is nearer than a
  // scenario of the same name.
  for (;;) {
    std::string id = prefix.empty() ? ref : prefix + "." + ref;
    if (result.model.elements.contains(id)) return nullptr;
    if (const Scenario* s = result.model.scenarios.find(id)) return s;
    if (prefix.empty()) return nullptr;
    auto dot = prefix.rfind('.');
    prefix.resize(dot == std::string::npos ? 0 : dot);
  }
}

/// The named line a reference names when no element has the name (`enrol` in `on enrol`).
const Relationship* named_line(const dsl::ParseResult& result, const std::string& ref) {
  if (!is_line_name(ref)) return nullptr;
  const Relationship* r = result.model.relationships.find(ref);
  return r && !result.model.elements.contains(ref) ? r : nullptr;
}

}  // namespace

std::optional<dsl::Span> definition(std::string_view text, std::size_t offset, const dsl::ParseResult& result) {
  auto at = reference_at(text, offset);
  if (!at) return std::nullopt;
  // Pointing at a dotted name resolves the prefix up to the cursor's segment.
  std::size_t segment_end = text.find('.', offset);
  std::string ref = segment_end != std::string_view::npos && segment_end < at->span.to
                        ? std::string(text.substr(at->span.from, segment_end - at->span.from))
                        : at->ref;
  if (const Scenario* s = scenario_reference(result, ref, offset)) {
    auto it = result.source_map.scenarios.find(s->id);
    if (it != result.source_map.scenarios.end()) return it->second.name;
  }
  const Element* el = resolve_reference(result, ref, offset);
  if (!el) {
    const Relationship* line = named_line(result, ref);
    auto decl = line ? result.source_map.relationships.find(line->id) : result.source_map.relationships.end();
    if (decl == result.source_map.relationships.end() || !decl->second.id) return std::nullopt;
    return *decl->second.id;
  }
  auto it = result.source_map.elements.find(el->id);
  return it == result.source_map.elements.end() ? std::nullopt : std::optional(it->second.name);
}

std::optional<Hover> hover(std::string_view text, std::size_t offset, const dsl::ParseResult& result) {
  auto at = reference_at(text, offset);
  if (!at) return std::nullopt;
  if (const Scenario* sc = scenario_reference(result, at->ref, offset)) {
    std::size_t steps = sc->steps.size();
    return Hover{"**" + sc->name + "** `scenario`\n\nid: `" + sc->id + "`\n\n" + std::to_string(steps) + " step" +
                     (steps == 1 ? "" : "s"),
                 at->span};
  }
  const Element* el = resolve_reference(result, at->ref, offset);
  if (!el) {
    const Relationship* line = named_line(result, at->ref);
    if (!line) return std::nullopt;
    auto end = [](const Endpoint& e) { return "`" + (e.relationship ? *e.relationship : e.element) + "`"; };
    return Hover{"**" + line->label.value_or(line->id) + "** `line`\n\nid: `" + line->id + "`\n\nfrom " +
                     end(line->source) + " to " + end(line->target),
                 at->span};
  }
  std::vector<std::string> lines{"**" + el->name + "** `" + el->kind + "`", "", "id: `" + el->id + "`"};
  if (!el->classifiers.empty()) {
    std::string line = el->classifiers.size() == 1 ? "classifier: " : "classifiers: ";
    for (std::size_t i = 0; i < el->classifiers.size(); ++i) {
      if (i) line += ", ";
      line += el->classifiers[i];
    }
    lines.push_back(std::move(line));
  }
  if (el->description && !el->description->empty()) {
    lines.emplace_back("");
    lines.push_back(*el->description);
  }
  std::size_t rels = 0;
  for (const auto& r : result.model.relationships)
    if (r.source.element == el->id || r.target.element == el->id) ++rels;
  if (rels) {
    lines.emplace_back("");
    lines.push_back(std::to_string(rels) + " relationship" + (rels > 1 ? "s" : ""));
  }
  std::string markdown;
  for (std::size_t i = 0; i < lines.size(); ++i) markdown += (i ? "\n" : "") + lines[i];
  return Hover{markdown, at->span};
}

std::vector<Completion> completions(std::string_view text, std::size_t offset, const dsl::ParseResult& result,
                                    const LibraryContext* libraries) {
  offset = std::min(offset, text.size());
  std::size_t line_start = 0;
  if (offset > 0) {
    auto nl = text.rfind('\n', offset - 1);
    line_start = nl == std::string_view::npos ? 0 : nl + 1;
  }
  const std::string before(text.substr(line_start, offset - line_start));
  auto element_completion = [](const Element& e) {
    return Completion{e.id, "element", e.kind + " — " + e.name, std::nullopt};
  };
  auto elements = [&] {
    std::vector<Completion> out;
    for (const auto& e : result.model.elements) out.push_back(element_completion(e));
    return out;
  };
  // What a line's end or an `on` may name: an element, or a named line (an association class on
  // its association, a note on a line).
  auto ends = [&] {
    auto out = elements();
    for (const auto& r : result.model.relationships)
      if (dsl::is_identifier(r.id) && !result.model.elements.contains(r.id))
        out.push_back({r.id, "line", "line" + (r.label ? " — " + *r.label : std::string()), std::nullopt});
    return out;
  };
  static const Regex kUse("^\\s*use\\s+\"[^\"]*$");
  static const Regex kKindRef("=\\s*(\\w+):\\w*$");
  static const Regex kKind("=\\s*\\w*$");
  static const Regex kShapeRef("\\bshape\\s+(\\w+):\\w*$");
  static const Regex kShape("\\bshape\\s+\\w*$");
  static const Regex kLayout("\\blayout\\s+\\w*$");
  static const Regex kDirection("\\bdirection\\s+\\w*$");
  static const Regex kArrow("(->|->>|-->|<->|\\]->)\\s*[\\w.]*$");
  static const Regex kArrowKind("<?-\\[\\s*[\\w:]*$");
  static const Regex kPin("\\bpin\\s+[\\w.]+\\s+[\\w.]*$");
  static const Regex kSelectors("\\b(include|exclude|pin|align|order|around|below|above)\\b[^\"]*$");
  // `of` and the element it names: a view's scope (kViewOf below), or an element fact such as
  // `c4:instance of bank.api`, after which the element's other clauses follow.
  static const Regex kOf("\\bof\\s+[\\w.]*$");
  static const Regex kNoteAnchor("^\\s*(note|text)(\\s+\\w+)?\\s+\"[^\"]*\"\\s+\\w*$");
  static const Regex kBoxAnchor("^\\s*box(\\s+\\w+)?(\\s+\"[^\"]*\")?\\s+\\w*$");
  static const Regex kLegendAnchor("^\\s*legend(\\s+\\w+)?\\s+\\w*$");
  static const Regex kProperty("^\\s*[\\w.:]+\\s+\\S.*$");
  // After `in` and its groups: a fact goes before `in`, so none is offered there.
  static const Regex kAfterIn("(^|\\s)in(\\s+[\\w.]+)*\\s+[\\w.]*$");
  // `on` after a declaration's head, or starting a line under it: the element it is attached to.
  static const Regex kOn("(^|\\s)on\\s+[\\w.]*$");
  static const Regex kTheme("(^\\s*theme|\\bextends)\\s+[\\w:]*$");
  static const Regex kNotation("^\\s*notation\\s+[\\w:]*$");
  static const Regex kStyleSelector("^\\s*style\\s+\\w*$");
  static const Regex kStyleValue("^\\s*(\\w+)\\s+\\w*$");
  static const Regex kStyleKey("^\\s*\\w*$");

  // The relationship kinds: async, the document's own and the used libraries'.
  auto relationship_kinds = [&] {
    std::vector<Completion> out{{std::string(kAsyncKind), "kind", "asynchronous flow, drawn dashed", std::nullopt}};
    for (const auto& k : result.model.kinds)
      if (is_relationship_kind(result.model.kinds, k.name) ||
          (libraries && libraries->set.has_relationship_kind(relationship_kind_root(result.model.kinds, k.name))))
        out.push_back({k.name, "kind", "kind = " + k.base.value_or(""), std::nullopt});
    if (libraries)
      for (const auto& [ref, label] : libraries->set.relationship_kinds())
        out.push_back({ref, "kind", label, std::nullopt});
    return out;
  };

  // The built-in kinds, then the ones the document declares.
  auto all_kinds = [&] {
    auto out = words(kKinds, "kind");
    for (const auto& k : result.model.kinds)
      out.push_back({k.name, "kind", "kind" + (k.base ? " = " + *k.base : std::string()), std::nullopt});
    return out;
  };

  if (kUse.test(before)) {
    std::vector<Completion> out;
    if (libraries)
      for (const auto& l : libraries->available) {
        std::string major = l.version.substr(0, l.version.find('.'));
        out.push_back({l.name, "value", l.version + (l.description ? " — " + *l.description : ""),
                       l.name + "@^" + major});
      }
    return out;
  }
  if (kTheme.test(before)) {
    std::vector<Completion> out;
    for (const auto& name : theme_names()) out.push_back({name, "value", "built-in theme", std::nullopt});
    for (const auto& t : result.model.themes) out.push_back({t.name, "value", "theme", std::nullopt});
    if (libraries)
      for (const auto& ref : libraries->set.theme_refs()) out.push_back({ref, "value", "library theme", std::nullopt});
    return out;
  }
  if (kNotation.test(before)) {
    std::vector<Completion> out;
    if (libraries)
      for (const auto& n : libraries->set.notations())
        out.push_back({n.ref, "value", n.label + (n.description ? " — " + *n.description : ""), std::nullopt});
    return out;
  }
  // Inside a decoration's `{ … }` look: keys and values alternate from the brace on, so the
  // number of whole words and strings before the cursor tells which one is being written.
  for (const auto& [view_id, view_source] : result.source_map.views)
    for (const auto& look : view_source.decoration_looks) {
      if (!(look.from < offset && offset <= look.to)) continue;
      if (offset == look.to && text[look.to - 1] == '}') break;
      const std::string_view written = text.substr(look.from + 1, offset - look.from - 1);
      // The parser's own tokens, comments left out, as whole words: a dotted name (`shop.web`)
      // is one, and so is a library's (`acme:blue`).
      const dsl::Lexed lexed = dsl::lex_source(written);
      struct Word {
        std::size_t from, to;
      };
      std::vector<Word> whole;
      for (std::size_t t = 0; t < lexed.tokens.size(); ++t) {
        const auto& token = lexed.tokens[t];
        const bool dot = token.kind == dsl::Lexeme::Kind::Punct && token.to - token.from == 1 &&
                         (written[token.from] == '.' || written[token.from] == ':');
        // `.` or `:` and the word after it extend the word before, spaced or not.
        if (dot && !whole.empty()) {
          whole.back().to = token.to;
          if (t + 1 < lexed.tokens.size() && lexed.tokens[t + 1].kind == dsl::Lexeme::Kind::Identifier)
            whole.back().to = lexed.tokens[++t].to;
          continue;
        }
        whole.push_back({token.from, token.to});
      }
      // The word under the cursor is the one being completed, not a whole one.
      if (!whole.empty() && whole.back().to == written.size()) whole.pop_back();
      if (whole.size() % 2 == 0) {
        // A legend's look takes keys of its own: the decoration whose span holds the look says.
        bool legend = false;
        if (const View* view = result.model.views.find(view_id))
          for (std::size_t i = 0; i < view_source.decorations.size() && i < view->decorations.size(); ++i)
            if (const auto& span = view_source.decorations[i]; span.from <= look.from && look.to <= span.to)
              legend = view->decorations[i].kind == DecorationKind::Legend;
        return words(legend ? legend_style_keys() : decoration_style_keys(), "property");
      }
      const Word& key = whole.back();
      return words(style_values(written.substr(key.from, key.to - key.from)), "value");
    }
  // Inside a theme declaration: its keys and `style` rules, then a rule's keys and their values.
  // A rule's selector is completed below, as the document's are, without the ids.
  bool in_theme = false;
  static const Regex kRelationshipSelector("^\\s*style\\s+relationship\\s+[\\w.]*$");
  for (std::size_t t = 0; t < result.source_map.themes.size(); ++t) {
    const auto& theme = result.source_map.themes[t];
    if (!(theme.body.from < offset && offset <= theme.body.to)) continue;
    if (offset == theme.body.to && text[theme.body.to - 1] == '}') break;
    in_theme = true;
    const auto* rules = t < result.model.themes.size() ? &result.model.themes[t].rules : nullptr;
    for (std::size_t i = 0; i < theme.rules.size(); ++i) {
      const auto& body = theme.rules[i].body;
      if (!(body.from < offset && offset <= body.to) || (offset == body.to && text[body.to - 1] == '}')) continue;
      if (auto m = kStyleValue.exec(before)) return words(style_values(m->str(1)), "value");
      if (!kStyleKey.test(before)) return {};
      // No `shape`: a theme colours what the document draws.
      const bool for_lines = rules && i < rules->size() && (*rules)[i].target == StyleTarget::Relationships;
      return words(for_lines ? kRelationshipStyleKeys : kElementStyleKeys, "property");
    }
    if (kStyleKey.test(before)) {
      auto out = words(theme_keys(), "property");
      out.push_back({"style", "keyword", std::nullopt, std::nullopt});
      return out;
    }
    // A rule's selector is completed below; a theme key's value has no list.
    if (!kStyleSelector.test(before) && !kRelationshipSelector.test(before)) return {};
    break;
  }
  // Inside a `kind` declaration: `shape`, `compartment` and the element style keys, then the key's
  // values.
  for (const auto& kind : result.source_map.kinds) {
    if (!(kind.body.from < offset && offset <= kind.body.to)) continue;
    if (offset == kind.body.to && kind.body.to > kind.body.from && text[kind.body.to - 1] == '}') break;
    if (kShape.test(before)) return words(base_shapes(), "value");
    if (auto m = kStyleValue.exec(before)) return words(style_values(m->str(1)), "value");
    if (kStyleKey.test(before)) {
      auto out = words({"shape", "compartment"}, "keyword");
      auto keys = words(kElementStyleKeys, "property");
      out.insert(out.end(), keys.begin(), keys.end());
      return out;
    }
    return {};
  }
  // Inside a `style` block: keys at the start of a line, then the key's values.
  for (std::size_t i = 0; i < result.source_map.styles.size() && i < result.model.styles.size(); ++i) {
    const auto& body = result.source_map.styles[i].body;
    if (!(body.from < offset && offset <= body.to)) continue;
    if (offset == body.to && body.to > body.from && text[body.to - 1] == '}') break;
    const bool for_elements = result.model.styles[i].target == StyleTarget::Elements;
    if (for_elements && kShape.test(before)) return words(base_shapes(), "value");
    if (auto m = kStyleValue.exec(before)) {
      return words(style_values(m->str(1)), "value");
    }
    if (kStyleKey.test(before)) {
      if (!for_elements) return words(kRelationshipStyleKeys, "property");
      auto out = words({"shape"}, "keyword");  // a rule says what a `shape` clause says, as a kind body
      auto keys = words(kElementStyleKeys, "property");
      out.insert(out.end(), keys.begin(), keys.end());
      return out;
    }
    return {};
  }
  bool in_model_body =
      result.source_map.model && result.source_map.model->from < offset && offset <= result.source_map.model->to;
  // `style relationship |`: a relationship kind, or a tag for every line.
  if (kRelationshipSelector.test(before) && !in_model_body) {
    auto out = words({"tag"}, "keyword");
    auto kinds = relationship_kinds();
    out.insert(out.end(), std::make_move_iterator(kinds.begin()), std::make_move_iterator(kinds.end()));
    return out;
  }
  if (kStyleSelector.test(before) && !in_model_body) {
    auto out = words({"*", "relationship", "tag"}, "keyword");
    // A relationship kind's rule starts with `relationship`, so a bare one is no selector.
    auto kinds = all_kinds();
    const auto lines = relationship_kinds();
    std::erase_if(kinds, [&](const Completion& k) {
      if (std::none_of(lines.begin(), lines.end(), [&](const Completion& l) { return l.label == k.label; }))
        return false;
      // A kind built on a library's shape that is also its line (`bpmn:message`) still styles elements.
      const std::string root = relationship_kind_root(result.model.kinds, k.label);
      return !(libraries && (libraries->set.has_kind(root) || libraries->set.has(root)));
    });
    out.insert(out.end(), std::make_move_iterator(kinds.begin()), std::make_move_iterator(kinds.end()));
    // An element's id styles that element alone; a theme's rule names kinds only.
    if (in_theme) return out;
    auto ids = elements();
    out.insert(out.end(), ids.begin(), ids.end());
    return out;
  }
  const bool in_scenario = std::any_of(result.source_map.scenarios.begin(), result.source_map.scenarios.end(),
                                      [&](const auto& entry) {
                                        const auto& body = entry.second.body;
                                        return body && body->from < offset && offset < body->to;
                                      });
  if (kArrowKind.test(before) && !in_scenario) return relationship_kinds();  // `a -[|` (messages have none)
  if (auto m = kKindRef.exec(before); m && libraries) return library_kinds(*libraries, m->str(1));
  if (kKind.test(before)) {
    auto out = all_kinds();
    // A scenario is declared in the model, not as a kind's base.
    static const Regex kKindDecl("^\\s*kind\\s+\\w+\\s*=\\s*\\w*$");
    if (!kKindDecl.test(before))
      out.push_back({"scenario", "keyword", "the steps of an interaction, drawn as a sequence or on the boxes", std::nullopt});
    if (libraries) {
      auto added = library_kinds(*libraries, std::nullopt);
      out.insert(out.end(), added.begin(), added.end());
    }
    return out;
  }
  if (auto m = kShapeRef.exec(before); m && libraries) return library_shapes(*libraries, m->str(1));
  if (kShape.test(before)) {
    auto out = words(kShapes, "value");
    if (libraries) {
      auto all = library_shapes(*libraries, std::nullopt);
      if (all.size() <= kMaxShapes) out.insert(out.end(), all.begin(), all.end());
      else
        for (const auto& a : libraries->set.aliases()) out.push_back({a + ":", "value", std::nullopt, std::nullopt});
    }
    return out;
  }
  if (kLayout.test(before)) return words(kAlgorithms, "value");
  if (kDirection.test(before)) return words(kDirections, "value");
  if (kArrow.test(before)) return ends();
  if (kPin.test(before)) return words({"below", "above", "left of", "right of", "at"}, "keyword");
  bool in_view = false;
  for (const auto& [_, s] : result.source_map.views) in_view = in_view || (s.body.from < offset && offset <= s.body.to);
  if (in_view && kNoteAnchor.test(before)) return words({"below", "above", "left of", "right of", "at"}, "keyword");
  if (in_view && kBoxAnchor.test(before)) return words({"around", "at"}, "keyword");
  // `legend [name] `: its anchor, as a note's (`legend below` goes on to the elements, below).
  if (in_view && kLegendAnchor.test(before) && !kSelectors.test(before))
    return words({"below", "above", "left of", "right of", "at"}, "keyword");
  // `include` and `exclude` also take `*`, kinds and `tag "…"`, as style blocks do, and `include`
  // takes `**`; `route`, and `connector` after its label, start with an end of the line, or a
  // relationship's name.
  static const Regex kIncludeList("\\b(include|exclude)\\b[^\"]*$");
  if (auto list = kIncludeList.exec(before)) {
    auto out = elements();
    auto more = list->view(1) == "include" ? words({"*", "**", "tag"}, "keyword") : words({"*", "tag"}, "keyword");
    out.insert(out.end(), more.begin(), more.end());
    auto kinds = all_kinds();
    out.insert(out.end(), kinds.begin(), kinds.end());
    return out;
  }
  static const Regex kRoute("\\b(route|connector\\s+\"[^\"]*\")\\s+\\w*$");
  if (kRoute.test(before)) {
    // An end of the line, or a line's name, as print and the canvas write it.
    auto out = elements();
    const dsl::RouteNumbers numbers(result.model);
    for (const auto& r : result.model.relationships)
      if (dsl::is_identifier(r.id))
        out.push_back({r.id, "value", "line " + dsl::route_ends(r, numbers), std::nullopt});
    return out;
  }
  static const Regex kViewOf("^\\s*view\\s+\\w+\\s+of\\s+[\\w.]*$");
  if (kViewOf.test(before)) {
    // A view of an element's children, or of a scenario.
    auto out = elements();
    for (const auto& s : result.model.scenarios)
      out.push_back({s.id, "element", "scenario \"" + s.name + "\"", std::nullopt});
    return out;
  }
  // A view's `of`; in the model, `of` is a fact (a c4 instance's), offered with the facts below.
  if (kSelectors.test(before) || (kOf.test(before) && !in_model_body)) return elements();

  bool in_model = result.source_map.model && result.source_map.model->from < offset && offset <= result.source_map.model->to;
  if (in_view) return words(kViewKeywords, "keyword");
  if (in_scenario) {
    auto out = words(kStepKeywords, "keyword");
    auto els = elements();
    out.insert(out.end(), els.begin(), els.end());
    return out;
  }
  // Whether the cursor is in a string, and whether an arrow outside the strings makes this a
  // relationship's line (an arrow in a label does not).
  std::string unquoted;
  bool in_string = false;
  for (std::size_t i = 0; i < before.size(); ++i) {
    if (in_string && before[i] == '\\') ++i;  // an escaped character, `\"` among them
    else if (before[i] == '"') in_string = !in_string;
    else if (!in_string) unquoted += before[i];
  }
  const bool on_line = unquoted.find("->") != std::string::npos;
  // The facts the kind of the declaration the cursor continues declares: its own line, or a line
  // under its head before anything else starts.
  std::vector<FactSpec> facts;
  const Element* element = nullptr;  // the declaration whose facts they are, when an element's
  if (in_model && !in_string && libraries) {
    std::uint32_t best = 0;
    const Relationship* line = nullptr;
    auto continues = [&](const dsl::Span& decl, const std::optional<dsl::Span>& body) {
      if (decl.from > offset || decl.from < best) return false;
      if (body && body->from < offset) return false;  // in its body, or after it
      // Nothing but blanks between its end and the cursor's line.
      const std::size_t end = std::min<std::size_t>(decl.to, line_start);
      return decl.to >= line_start || text.substr(end, line_start - end).find_first_not_of(" \t\r\n") == std::string_view::npos;
    };
    for (const auto& [id, src] : result.source_map.elements)
      if (continues(src.decl, src.body)) {
        best = src.decl.from;
        element = result.model.elements.find(id);
        line = nullptr;
      }
    for (const auto& [id, src] : result.source_map.relationships)
      if (continues(src.decl, std::nullopt)) {
        best = src.decl.from;
        line = result.model.relationships.find(id);
        element = nullptr;
      }
    const auto lookup = libraries->set.lookup();
    const auto bases = libraries->set.kind_bases();
    if (element) facts = library::element_fact_specs(result.model.kinds, element->written_kind(), lookup, bases);
    if (line) facts = library::relationship_fact_specs(result.model, *line, lookup, bases);
  }
  if (!facts.empty()) {
    // `trigger |`: the fact's values, or the elements it may name.
    static const Regex kFactValue("(^|\\s)(\\w+)\\s+[\\w.]*$");
    if (auto m = kFactValue.exec(before))
      if (const FactSpec* spec = find_fact_spec(facts, m->str(2))) {
        if (spec->type == FactType::Element && element) {
          // What the inspector's pop-up offers (a c4 instance's `of`: what C4 deploys).
          std::vector<Completion> out;
          for (const auto& found : library::element_fact_choices(result.model, *element, libraries->set))
            if (found.fact == spec->name)
              for (const auto& option : found.elements)
                if (option.offered)
                  if (const Element* e = result.model.elements.find(option.id)) out.push_back(element_completion(*e));
          return out;
        }
        if (spec->type == FactType::Element || spec->type == FactType::Elements) return elements();
        std::vector<Completion> out;
        for (const auto& w : library::fact_words(*spec))
          out.push_back({w, "value", w == spec->default_value ? std::optional<std::string>("default") : std::nullopt,
                         std::nullopt});
        return out;
      }
  }
  if (in_model && !in_string && !on_line && kOn.test(before)) return ends();
  // `of` in the model where the declaration's facts could not be read (it does not parse yet).
  if (in_model && !in_string && kOf.test(before)) return elements();
  // After an end clause's keyword, its role or its facts: another fact, or the next clause.
  static const Regex kEnd(
      "(^|\\s)(source|target)(\\s+\"[^\"]*\")?(\\s+(multiplicity\\s+\"[^\"]*\"|qualifier\\s+\"[^\"]*\"|"
      "navigable|not\\s+navigable|composite|shared|owned))*(\\s+not)?\\s+\\w*$");
  if (in_model && !in_string && kEnd.test(before)) {
    // `not` takes `navigable` only.
    static const Regex kNot("\\snot\\s+\\w*$");
    if (kNot.test(before)) return words(std::vector<std::string>{"navigable"}, "keyword");
    auto out = words(kEndFacts, "keyword");
    auto more = words(kLineKeywords, "keyword");
    out.insert(out.end(), more.begin(), more.end());
    return out;
  }
  // The words of the compartments of the element whose head or lines this line continues: the
  // head is on this line, or the declaration ends at the end of the line above.
  auto compartment_words = [&] {
    std::vector<Completion> out;
    const Element* owner = nullptr;
    std::uint32_t owner_from = 0;
    for (const auto& [id, src] : result.source_map.elements) {
      if (src.decl.from >= offset || (src.body && src.body->from < offset)) continue;
      if (src.decl.to < line_start) {
        std::string_view gap = text.substr(src.decl.to, line_start - src.decl.to);
        if (std::count(gap.begin(), gap.end(), '\n') != 1 ||
            gap.find_first_not_of(" \t\r\n") != std::string_view::npos)
          continue;
      }
      if (owner && owner_from >= src.decl.from) continue;
      owner = result.model.elements.find(id);
      owner_from = src.decl.from;
    }
    if (!owner) return out;
    // The document's libraries, or without them the built-in libraries it uses.
    std::optional<library::Resolution> builtin;
    if (!libraries)
      builtin = library::resolve_uses(result.model.libraries.value_or(std::vector<LibraryUse>{}),
                                      {library::builtin_source()});
    const library::LibrarySet& set = libraries ? libraries->set : builtin->set;
    const KindResolver kinds = [&set](const std::string& ref) { return set.kind(ref); };
    if (auto names = library::kind_compartments(result.model.kinds, owner->kind, kinds))
      for (const auto& name : *names)
        out.push_back({name, "keyword", "a line of its " + name + " compartment", std::nullopt});
    return out;
  };
  if (kProperty.test(before)) {
    auto out = words(on_line ? kLineKeywords : kPropertyKeywords, "keyword");
    if (!on_line) {
      auto own = compartment_words();
      out.insert(out.end(), own.begin(), own.end());
    }
    for (const auto& spec : kAfterIn.test(before) ? std::span<const FactSpec>{} : std::span<const FactSpec>(facts)) {
      std::string detail = spec.description.empty() ? std::string(fact_type_name(spec.type)) : spec.description;
      if (spec.type == FactType::Values) {
        detail += " (";
        for (std::size_t i = 0; i < spec.values.size(); ++i) detail += (i ? ", " : "") + spec.values[i];
        detail += ")";
      }
      out.push_back({spec.name, "property", detail, std::nullopt});
    }
    return out;
  }
  if (in_model) {
    auto out = words(kModelKeywords, "keyword");
    auto own = compartment_words();  // a line under a declaration may add to its compartments
    out.insert(out.end(), own.begin(), own.end());
    auto els = elements();
    out.insert(out.end(), els.begin(), els.end());
    if (libraries)
      for (const auto& p : libraries->set.palette())
        if (p.type == "fragment")
          out.push_back({p.ref, "snippet", p.label + (p.description ? " — " + *p.description : ""),
                         fragment_snippet(*libraries, p.alias, p.id)});
    return out;
  }
  return words(kTopKeywords, "keyword");
}

}  // namespace dd::lsp
