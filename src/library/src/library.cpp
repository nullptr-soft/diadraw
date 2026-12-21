// Port of packages/library/src: semver.ts, manifest.ts, bundle.ts and set.ts.

#include "diadraw/library/library.hpp"
#include "diadraw/library/builtin.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <iterator>
#include <cmath>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <set>
#include <map>
#include <utility>
#include <unordered_map>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/json.hpp"
#include "c4.hpp"
#include "svg_sanitize.hpp"

namespace dd::library {

using js::Regex;

namespace {


std::string js_trimmed(std::string_view s) { return std::string(js_trim(s)); }

/// For a dependency's name written with a dot (`c4.database`, the old spelling): how it is written
/// now, `c4:database`, as a clause to add to the message; empty for any other name.
std::string dotted_ref_hint(std::string_view name) {
  const auto dot = name.find('.');
  if (dot == std::string_view::npos || name.find(':') != std::string_view::npos) return {};
  std::string now(name);
  now[dot] = ':';
  return "; a dependency's is written " + now;
}

/// JavaScript `String(v)` of a JSON value; `undefined` when missing.
std::string js_string(const Json* v) {
  if (!v) return "undefined";
  if (v->is_null()) return "null";
  if (v->is_bool()) return v->as_bool() ? "true" : "false";
  if (v->is_number()) return js_number_string(v->as_number());
  if (v->is_string()) return v->as_string();
  if (v->is_array()) {
    std::string out;
    for (std::size_t i = 0; i < v->as_array().size(); ++i) {
      if (i) out += ",";
      const Json& x = v->as_array()[i];
      if (!x.is_null()) out += js_string(&x);
    }
    return out;
  }
  return "[object Object]";
}
/// JavaScript `Number(v)`.
double js_number(const Json* v) {
  if (!v) return std::nan("");
  if (v->is_null()) return 0;
  if (v->is_bool()) return v->as_bool() ? 1 : 0;
  if (v->is_number()) return v->as_number();
  if (v->is_string()) return js_to_number(v->as_string());
  if (v->is_array()) return js_to_number(js_string(v));
  return std::nan("");
}
/// JavaScript truthiness of a JSON value.
bool truthy(const Json* v) {
  if (!v || v->is_null()) return false;
  if (v->is_bool()) return v->as_bool();
  if (v->is_number()) return v->as_number() != 0 && !std::isnan(v->as_number());
  if (v->is_string()) return !v->as_string().empty();
  return true;
}
const std::string* string_of(const Json* v) { return v && v->is_string() ? &v->as_string() : nullptr; }
const Json::Object& members(const Json* v) {
  static const Json::Object kEmpty;
  return v && v->is_object() ? v->as_object() : kEmpty;
}

/// `parseFloat(text)`.
double parse_float(std::string_view text) {
  static const Regex kFloat(R"re(^[+-]?(Infinity|(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?))re");
  std::string_view t = js_trim(text);
  t = text.substr(static_cast<std::size_t>(t.data() - text.data()));
  auto m = kFloat.exec(t);
  if (!m) return std::nan("");
  return js_to_number(m->view(0));
}

std::string title_case(std::string_view id) {
  static const Regex kUnderscore("_", "g");
  static const Regex kCamel("([a-z])([A-Z])", "g");
  static const Regex kFirst("^\\w");
  std::string s = kUnderscore.replace(id, " ", true);
  s = kCamel.replace(s, "$1 $2", true);
  return kFirst.replace(s, [](const js::Match& m) { return js::to_upper(m.view(0)); }, false);
}

// ── semver internals ───────────────────────────────────────────────────────────────────────────

enum class Op { Lt, Le, Gt, Ge, Eq };
struct Comparator {
  Op op;
  Version v;
};

Version v3(double major, double minor = 0, double patch = 0) { return {major, minor, patch, {}}; }

struct Partial {
  std::optional<double> parts[3];
  std::string pre;
};

std::optional<Partial> partial(std::string_view text) {
  static const Regex kPartial(R"re(^v?(\d+|x|X|\*)?(?:\.(\d+|x|X|\*))?(?:\.(\d+|x|X|\*))?(?:-([0-9A-Za-z.-]+))?$)re");
  auto m = kPartial.exec(text);
  if (!m) return std::nullopt;
  Partial p;
  for (int i = 0; i < 3; ++i) {
    if (!m->has(static_cast<std::size_t>(i + 1))) continue;
    std::string s = m->str(static_cast<std::size_t>(i + 1));
    if (s == "x" || s == "X" || s == "*") continue;
    p.parts[i] = js_to_number(s);
  }
  p.pre = m->str(4);
  return p;
}

std::string fill(std::string_view text) {
  std::string t(text);
  if (!t.empty() && t[0] == 'v') t.erase(0, 1);
  std::vector<std::string> p;
  std::size_t start = 0;
  for (std::size_t i = 0; i <= t.size(); ++i)
    if (i == t.size() || t[i] == '.') {
      p.push_back(t.substr(start, i - start));
      start = i + 1;
    }
  while (p.size() < 3) p.emplace_back("0");
  std::string out;
  for (std::size_t i = 0; i < p.size(); ++i) out += (i ? "." : "") + p[i];
  return out;
}

/// The upper bound of a partial version: `<=1.2` means `<1.3.0`, `<1.2` means `<1.2.0`.
std::vector<Comparator> upper(const std::optional<double> (&parts)[3], Op op) {
  const auto& a = parts[0];
  const auto& b = parts[1];
  const auto& c = parts[2];
  if (!a) return {};
  if (!b) return {{Op::Lt, op == Op::Le ? v3(*a + 1) : v3(*a)}};
  if (!c) return {{Op::Lt, op == Op::Le ? v3(*a, *b + 1) : v3(*a, *b)}};
  return {{op, v3(*a, *b, *c)}};
}

std::optional<std::vector<Comparator>> comparators(std::string_view term) {
  static const Regex kSpaces("\\s+");
  static const Regex kOp("^(\\^|~|>=|<=|>|<|=)?(.*)$");
  std::vector<std::string> tokens;
  for (auto& t : kSpaces.split(js_trim(term)))
    if (!t.empty()) tokens.push_back(t);
  std::vector<Comparator> out;
  // `1.2 - 2.3` hyphen ranges.
  if (tokens.size() == 3 && tokens[1] == "-") {
    auto lo = parse_version(fill(tokens[0]));
    auto hi = partial(tokens[2]);
    if (!lo || !hi) return std::nullopt;
    out.push_back({Op::Ge, *lo});
    for (auto& c : upper(hi->parts, Op::Le)) out.push_back(c);
    return out;
  }
  for (const auto& token : tokens) {
    auto m = kOp.exec(token);
    if (!m) return std::nullopt;
    std::string op = m->str(1);
    auto p = partial(m->view(2));
    if (!p) return std::nullopt;
    const auto& a = p->parts[0];
    const auto& b = p->parts[1];
    const auto& c = p->parts[2];
    const bool exact = a && b && c;
    Version base = exact ? *parse_version(js_number_string(*a) + "." + js_number_string(*b) + "." +
                                         js_number_string(*c) + (p->pre.empty() ? "" : "-" + p->pre))
                         : v3(a.value_or(0), b.value_or(0), c.value_or(0));
    if (!a) {
      if (op == "<" || op == ">") return std::vector<Comparator>{{Op::Lt, v3(0)}};  // nothing
      continue;                                                                       // `*`
    }
    if (op == "^") {
      out.push_back({Op::Ge, base});
      out.push_back({Op::Lt, *a > 0 || !b ? v3(*a + 1) : *b > 0 || !c ? v3(0, *b + 1) : v3(0, 0, *c + 1)});
    } else if (op == "~") {
      out.push_back({Op::Ge, base});
      out.push_back({Op::Lt, !b ? v3(*a + 1) : v3(*a, *b + 1)});
    } else if (op == ">=" || op == ">") {
      if (exact || op == ">=") out.push_back({op == ">=" ? Op::Ge : Op::Gt, base});
      else out.push_back({Op::Ge, !b ? v3(*a + 1) : v3(*a, *b + 1)});
    } else if (op == "<") {
      out.push_back({Op::Lt, base});
    } else if (op == "<=") {
      for (auto& u : upper(p->parts, Op::Le)) out.push_back(u);
    } else if (exact) {
      out.push_back({Op::Eq, base});
    } else {
      out.push_back({Op::Ge, base});
      for (auto& u : upper(p->parts, Op::Le)) out.push_back(u);
    }
  }
  return out;
}

bool test(const Comparator& c, const Version& x) {
  int d = compare_versions(x, c.v);
  switch (c.op) {
    case Op::Lt: return d < 0;
    case Op::Le: return d <= 0;
    case Op::Gt: return d > 0;
    case Op::Ge: return d >= 0;
    case Op::Eq: return d == 0;
  }
  return false;
}

std::vector<std::string> split_on(std::string_view s, std::string_view sep) {
  std::vector<std::string> out;
  std::size_t start = 0;
  for (;;) {
    auto at = s.find(sep, start);
    if (at == std::string_view::npos) {
      out.emplace_back(s.substr(start));
      return out;
    }
    out.emplace_back(s.substr(start, at - start));
    start = at + sep.size();
  }
}

/// The notation `alias:name` of the library under `alias`: its manifest entry, or null for a
/// notation of another library, or one the library does not have.
const Json* notation_entry(const Json* lib, std::string_view alias, std::string_view notation) {
  auto dot = notation.find(':');
  if (!lib || dot == std::string_view::npos || notation.substr(0, dot) != alias) return nullptr;
  const Json* notations = lib->get("notations");
  const Json* entry = notations && notations->is_object() ? notations->get(notation.substr(dot + 1)) : nullptr;
  return entry && entry->is_object() ? entry : nullptr;
}

/// The facts a library's relationship kinds give their targets (`targetFacts`): `weak`.
std::set<std::string, std::less<>> given_facts(const Json& lib) {
  std::set<std::string, std::less<>> given;
  if (!lib.is_object()) return given;
  for (const auto& [_, r] : members(lib.get("relationships")))
    for (const auto& [line_fact, target] : members(r.is_object() ? r.get("targetFacts") : nullptr))
      if (const std::string* t = string_of(&target)) given.insert(*t);
  return given;
}

/// Whether a notation draws the view's elements and lines in draw_in_notation's ways: it moves,
/// leaves out or adds them, orders a table's rows, or draws a fact a line gives its target.
bool redraws(const Json& lib, const Json& notation) {
  const auto given = given_facts(lib);
  for (const auto& [_, k] : members(notation.get("kinds"))) {
    if (!k.is_object()) continue;
    if (truthy(k.get("attached")) || truthy(k.get("hidden")) || truthy(k.get("keyArea"))) return true;
    for (const auto& [fact, look] : members(k.get("factStyles")))
      if (given.count(fact)) return true;
  }
  for (const auto& [_, r] : members(notation.get("relationships")))
    if (r.is_object() && (truthy(r.get("node")) || truthy(r.get("nest")))) return true;
  return false;
}

// The keys that say what a kind is rather than how it is drawn: a notation's drawing of a kind
// may not set them (validate_manifest reports them), and drawn_by leaves them out.
constexpr std::array<std::string_view, 12> kKindsOwn{
    "label", "description", "category", "keywords", "stereotype", "kind", "facts", "compartments", "closed",
    "abstract", "on", "owns"};

bool kinds_own(std::string_view key) { return std::ranges::find(kKindsOwn, key) != kKindsOwn.end(); }

/// The same for a relationship kind's drawing.
bool relationship_kinds_own(std::string_view key) {
  return key == "ends" || key == "facts" || key == "label" || key == "description" || key == "targetFacts" ||
         key == "participationEnd" || key == "twoWay";
}

/// `over`'s keys laid over `entry`'s: they win, and its `style` keys win one by one. `skip` leaves
/// keys out, and so is a null (which validate_manifest reports): a drawing cannot clear a key.
Json laid_over(const Json& entry, const Json& over, bool (*skip)(std::string_view) = nullptr) {
  Json out = entry;
  for (const auto& [key, value] : over.as_object()) {
    if (value.is_null() || (skip && skip(key))) continue;
    if (key == "style" && value.is_object()) {
      const Json* own = entry.get("style");
      Json style = own && own->is_object() ? *own : Json::object();
      for (const auto& [k, v] : value.as_object())
        if (!v.is_null()) style.set(k, v);
      out.set("style", std::move(style));
    } else {
      out.set(key, value);
    }
  }
  return out;
}

/// A notation's drawing of the kind `id` (in `group`, `kinds` or `relationships`) laid over the
/// kind's own entry, without the keys that are the kind's own; nullopt when it does not draw it.
std::optional<Json> drawn_by(const Json& entry, const Json* notation, const char* group, std::string_view id) {
  const Json* drawings = notation ? notation->get(group) : nullptr;
  const Json* over = drawings && drawings->is_object() ? drawings->get(id) : nullptr;
  if (!over || !over->is_object()) return std::nullopt;
  return laid_over(entry, *over, std::string_view(group) == "relationships" ? relationship_kinds_own : kinds_own);
}

}  // namespace

// ── semver ─────────────────────────────────────────────────────────────────────────────────────

std::optional<Version> parse_version(std::string_view text) {
  static const Regex kVersion(R"re(^v?(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$)re");
  static const Regex kDigits("^\\d+$");
  auto m = kVersion.exec(js_trim(text));
  if (!m) return std::nullopt;
  Version v{js_to_number(m->view(1)), js_to_number(m->view(2)), js_to_number(m->view(3)), {}};
  if (m->has(4) && !m->view(4).empty())
    for (const auto& p : split_on(m->view(4), ".")) {
      if (kDigits.test(p)) v.pre.emplace_back(js_to_number(p));
      else v.pre.emplace_back(p);
    }
  return v;
}

bool is_version(std::string_view text) { return parse_version(text).has_value(); }

int compare_versions(const Version& a, const Version& b) {
  if (a.major != b.major) return a.major < b.major ? -1 : 1;
  if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
  if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
  // A pre-release sorts before its release.
  if (a.pre.empty() || b.pre.empty()) {
    auto d = static_cast<long>(b.pre.size()) - static_cast<long>(a.pre.size());
    return d < 0 ? -1 : d > 0 ? 1 : 0;
  }
  for (std::size_t i = 0; i < std::max(a.pre.size(), b.pre.size()); ++i) {
    if (i >= a.pre.size()) return -1;
    if (i >= b.pre.size()) return 1;
    const auto& x = a.pre[i];
    const auto& y = b.pre[i];
    if (x == y) continue;
    const double* xn = std::get_if<double>(&x);
    const double* yn = std::get_if<double>(&y);
    if (xn && yn) return *xn < *yn ? -1 : 1;
    if (xn) return -1;
    if (yn) return 1;
    return std::get<std::string>(x) < std::get<std::string>(y) ? -1 : 1;
  }
  return 0;
}

bool is_valid_range(std::string_view range) {
  for (const auto& term : split_on(range, "||"))
    if (!comparators(term)) return false;
  return true;
}

bool satisfies(std::string_view version, std::string_view range) {
  auto x = parse_version(version);
  if (!x) return false;
  for (const auto& term : split_on(range, "||")) {
    auto cs = comparators(term);
    if (!cs) continue;
    // Pre-releases only match a range that names a pre-release of the same version.
    if (!x->pre.empty() && std::none_of(cs->begin(), cs->end(), [&](const Comparator& c) {
          return !c.v.pre.empty() && c.v.major == x->major && c.v.minor == x->minor && c.v.patch == x->patch;
        }))
      continue;
    if (std::all_of(cs->begin(), cs->end(), [&](const Comparator& c) { return test(c, *x); })) return true;
  }
  return false;
}

std::optional<std::string> max_satisfying(const std::vector<std::string>& versions, std::string_view range) {
  std::vector<std::string> ok;
  for (const auto& v : versions)
    if (satisfies(v, range)) ok.push_back(v);
  if (ok.empty()) return std::nullopt;
  std::stable_sort(ok.begin(), ok.end(), [](const std::string& a, const std::string& b) {
    return compare_versions(*parse_version(a), *parse_version(b)) < 0;
  });
  return ok.back();
}

// ── manifests ──────────────────────────────────────────────────────────────────────────────────

bool is_library_name(std::string_view name) {
  static const Regex kName("^(@[a-z0-9][a-z0-9._-]*\\/)?[a-z0-9][a-z0-9._-]*$");
  return kName.test(name) && utf16_length(name) <= 214;
}

std::vector<ManifestIssue> validate_manifest(const Json& m) {
  static const Regex kShapeId("^[A-Za-z_][A-Za-z0-9_]*$");
  std::vector<ManifestIssue> issues;
  auto error = [&](std::string message, std::optional<std::string> path = std::nullopt) {
    issues.push_back({true, std::move(message), path && !path->empty() ? path : std::nullopt});
  };
  auto warn = [&](std::string message, std::optional<std::string> path = std::nullopt) {
    issues.push_back({false, std::move(message), path && !path->empty() ? path : std::nullopt});
  };
  static const std::set<std::string, std::less<>> kElementKeys(element_style_keys().begin(),
                                                               element_style_keys().end());
  static const std::set<std::string, std::less<>> kLineKeys(relationship_style_keys().begin(),
                                                             relationship_style_keys().end());
  // A kind's, relationship kind's or theme rule's `style`: an object of string style keys, or null.
  auto check_style = [&](const Json* style, const std::string& path, const std::set<std::string, std::less<>>& keys,
                         const std::string& whose, const std::string& what) {
    if (!style || style->is_null()) return;
    if (!style->is_object()) {
      error(whose + " style is an object of style keys", path + ".style");
      return;
    }
    for (const auto& [key, value] : members(style)) {
      if (!value.is_string()) error("A style value is a string", path + ".style." + key);
      else if (!keys.count(key)) warn("Unknown " + what + " style key \"" + key + "\"", path + ".style." + key);
    }
  };
  // A kind's, relationship kind's or plainRelationship's `facts`: name → {values | type, default?,
  // description?}.
  auto check_facts = [&](const Json* facts, const std::string& path) {
    if (!facts || facts->is_null()) return;
    if (!facts->is_object()) {
      error("facts is an object of fact names", path + ".facts");
      return;
    }
    for (const auto& [name, f] : members(facts)) {
      const std::string at = path + ".facts." + name;
      if (!kShapeId.test(name)) error("Fact name \"" + name + "\" is not an identifier", at);
      else if (is_style_key(name))
        error("\"" + name + "\" is a style key, a look written in a style rule, and cannot be a fact", at);
      else if (is_reserved_fact_name(name))
        error("\"" + name + "\" is a clause of every declaration and cannot be a fact", at);

      if (!f.is_object()) {
        error("A fact is an object with values or a type", at);
        continue;
      }
      const Json* values = f.get("values");
      const Json* type = f.get("type");
      if ((values != nullptr) == (type != nullptr)) {
        error("A fact has either values or a type", at);
        continue;
      }
      std::vector<std::string> words;
      if (values) {
        if (!values->is_array() || values->as_array().empty()) {
          error("A fact's values are a list of words", at + ".values");
          continue;
        }
        for (const auto& v : values->as_array()) {
          const std::string* w = string_of(&v);
          if (!w || !kShapeId.test(*w)) {
            error("A fact's value is a word", at + ".values");
            continue;
          }
          if (std::find(words.begin(), words.end(), *w) != words.end())
            error("Value \"" + *w + "\" is listed twice", at + ".values");
          words.push_back(*w);
        }
      } else {
        const std::string* t = string_of(type);
        if (!t || (*t != "bool" && *t != "text" && *t != "element" && *t != "elements")) {
          error("A fact's type is bool, text, element or elements", at + ".type");
          continue;
        }
        if (*t == "bool") words = {"true", "false"};
        if ((*t == "element" || *t == "elements") && f.get("default"))
          error("An element fact has no default", at + ".default");
      }
      if (const Json* d = f.get("default"); d && !d->is_null()) {
        const std::string* t = string_of(type);
        if (t && *t == "bool") {
          if (!d->is_bool()) error("A bool fact's default is true or false", at + ".default");
        } else if (!d->is_string()) {
          error("A fact's default is a string", at + ".default");
        } else if (!words.empty() && std::find(words.begin(), words.end(), d->as_string()) == words.end()) {
          error("Default \"" + d->as_string() + "\" is not one of the fact's values", at + ".default");
        }
      }
      if (const Json* d = f.get("description"); d && !d->is_null() && !d->is_string())
        error("description must be a string", at + ".description");
      for (const auto& [key, _] : f.as_object())
        if (key != "values" && key != "type" && key != "default" && key != "description")
          warn("Unknown fact key \"" + key + "\"", at + "." + key);
    }
  };
  // A fact a kind's notation names must be one the kind declares, when it declares its facts.
  // A fact a relationship kind gives its target (`targetFacts`) is one too: an identifying
  // line's weak entity.
  const auto given = given_facts(m);
  auto check_fact_name = [&](const Json& kind, const std::string& fact, const std::string& at) {
    const Json* facts = kind.get("facts");
    if (facts && facts->is_object() && !facts->get(fact) && !given.count(fact))
      warn("The kind declares no fact \"" + fact + "\"", at);
  };
  // The look a fact adds when it holds: `"factStyles": { "identifying": { "dashed": "0" } }`.
  // `facts_of` is the entry that declares the facts: the kind itself, or for a notation's drawing
  // the kind with the drawing laid over it.
  auto check_fact_looks = [&](const Json& kind, const Json& facts_of, const std::string& path,
                              const std::set<std::string, std::less<>>& keys, const std::string& what) {
    const Json* looks = kind.get("factStyles");
    if (!looks || looks->is_null()) return;
    if (!looks->is_object()) {
      error("factStyles must be an object of facts", path + ".factStyles");
      return;
    }
    for (const auto& [fact, look] : members(looks)) {
      const std::string at = path + ".factStyles." + fact;
      if (!look.is_object()) {
        error("A fact's look is an object of style keys", at);
        continue;
      }
      for (const auto& [key, value] : members(&look)) {
        if (!value.is_string()) error("A style value is a string", at + "." + key);
        else if (!keys.count(key)) warn("Unknown " + what + " style key \"" + key + "\"", at + "." + key);
      }
      check_fact_name(facts_of, fact, at);
    }
  };
  if (!m.is_object() && !m.is_array()) {
    error("The manifest is not a JSON object");
    return issues;
  }
  const std::string* name = string_of(m.get("name"));
  if (!name || !is_library_name(*name))
    error("name must be lowercase letters, digits, \"-\", \".\" or \"_\", optionally @scope/", "name");
  const std::string* version = string_of(m.get("version"));
  if (!version || !is_version(*version)) error("version must be a semver version such as 1.0.0", "version");
  const std::string* license = string_of(m.get("license"));
  if (!license || js_trim(*license).empty()) error("license must be an SPDX licence expression", "license");
  const Json* shapes = m.get("shapes");
  const Json* composites = m.get("composites");
  const Json* kinds = m.get("kinds");
  const Json* fragments = m.get("fragments");
  for (const auto& [id, s] : members(shapes)) {
    if (!kShapeId.test(id)) error("Shape name \"" + id + "\" is not an identifier", "shapes." + id);
    if (!truthy(&s) || !(s.is_object() || s.is_array())) error("A shape is an object", "shapes." + id);
    else if (!truthy(s.get("svg")) && !truthy(s.get("base")))
      warn("Shape has neither svg nor base; it draws as a box", "shapes." + id);
  }
  static const std::set<std::string, std::less<>> kThemeKeys(theme_keys().begin(), theme_keys().end());
  for (const auto& [id, t] : members(m.get("themes"))) {
    std::string path = "themes." + id;
    if (!kShapeId.test(id)) error("Theme name \"" + id + "\" is not an identifier", path);
    if (!t.is_object()) {
      error("A theme is an object", path);
      continue;
    }
    for (const auto& [k, v] : t.as_object()) {
      if (k == "extends" || k == "label" || k == "description") continue;
      if (k == "nodes" || k == "edge" || k == "edgeText") {
        error(k == "nodes" ? "A theme's look for a kind is a rule: write \"rules\": [{ \"kind\": …, \"style\": { … } }]"
                           : "A theme colours lines with a rule: write \"rules\": [{ \"target\": \"relationships\", "
                             "\"style\": { \"" +
                                 std::string(k == "edge" ? "stroke" : "fontColor") + "\": … } }]",
              path + "." + k);
        continue;
      }
      if (k == "rules") {
        if (!v.is_array()) {
          error("A theme's rules are an array", path + ".rules");
          continue;
        }
        for (std::size_t i = 0; i < v.as_array().size(); ++i) {
          const Json& rule = v.as_array()[i];
          const std::string at = path + ".rules." + std::to_string(i);
          if (!rule.is_object()) {
            error("A theme's rule is an object of target, kind, tag and style", at);
            continue;
          }
          const Json* target = rule.get("target");
          if (target && !(target->is_string() && (target->as_string() == "elements" ||
                                                  target->as_string() == "relationships")))
            error("A rule's target is \"elements\" or \"relationships\"", at + ".target");
          const bool for_lines = target && target->is_string() && target->as_string() == "relationships";
          for (const char* key : {"kind", "tag"})
            if (const Json* value = rule.get(key); value && !value->is_string())
              error(std::string("A rule's ") + key + " is a string", at + "." + key);
          // A kind without a colon is built in or the library's own; `alias:kind` is a
          // dependency's, which is checked where the library is used.
          if (const std::string* kind = string_of(rule.get("kind")); kind && kind->find(':') == std::string::npos) {
            std::vector<std::string> known;
            if (for_lines) {
              known.emplace_back(kAsyncKind);
              for (const auto& [line, _] : members(m.get("relationships"))) known.push_back(line);
            } else {
              known = builtin_kinds();
              for (const auto& [own_kind, _] : members(m.get("kinds"))) known.push_back(own_kind);
              for (const auto& [shape_id, shape] : members(shapes))
                if (shape.is_object() && string_of(shape.get("kind"))) known.push_back(shape_id);
            }
            if (std::find(known.begin(), known.end(), *kind) == known.end()) {
              auto near = closest(*kind, known);
              warn(std::string("No ") + (for_lines ? "relationship kind" : "kind") + " \"" + *kind +
                       "\" in this library or built in" + (near ? "; did you mean " + *near + "?" : "") +
                       dotted_ref_hint(*kind),
                   at + ".kind");
            }
          }
          const Json* style = rule.get("style");
          if (style && style->is_object() && style->get("shape"))
            error("A theme colours what a document draws and cannot set a shape", at + ".style.shape");
          else
            check_style(style, at, for_lines ? kLineKeys : kElementKeys, "A rule's",
                        for_lines ? "relationship" : "element");
          for (const auto& [key, _] : rule.as_object())
            if (key != "target" && key != "kind" && key != "tag" && key != "style")
              warn("Unknown rule key \"" + key + "\"", at + "." + key);
        }
        continue;
      }
      if (!kThemeKeys.count(k)) warn("Unknown theme key \"" + k + "\"", path + "." + k);
    }
  }
  const Json* dependencies = m.get("dependencies");
  for (const auto& [id, c] : members(composites)) {
    if (!kShapeId.test(id)) error("Composite name \"" + id + "\" is not an identifier", "composites." + id);
    if (truthy(shapes ? shapes->get(id) : nullptr))
      error("\"" + id + "\" is both a shape and a composite", "composites." + id);
    if (!(js_number(c.get("width")) > 0) || !(js_number(c.get("height")) > 0))
      error("A composite needs a width and height", "composites." + id);
    const Json* parts = c.get("parts");
    if (parts && parts->is_array())
      for (std::size_t i = 0; i < parts->as_array().size(); ++i) {
        const Json& part = parts->as_array()[i];
        std::string shape = js_string(part.get("shape"));
        bool local = shape.find(':') == std::string::npos;
        std::string path = "composites." + id + ".parts." + std::to_string(i);
        if (local && !truthy(shapes ? shapes->get(shape) : nullptr))
          error("Part \"" + shape + "\" is not a shape of this library" + dotted_ref_hint(shape), path);
        std::string alias = shape.substr(0, shape.find(':'));
        bool known = false;
        for (const auto& [dep, _] : members(dependencies)) known = known || default_library_alias(dep) == alias;
        if (!local && !known) warn("Part \"" + shape + "\" refers to a library that is not a dependency", path);
      }
  }
  // The first answer `look(entry, id)` gives, from the kind `kind_id` of this manifest up the
  // library's kinds it is built on (nullopt to go on up); false when none answers.
  auto nearest_up = [&](const std::string& kind_id, const auto& look) {
    std::set<std::string, std::less<>> seen;
    for (std::string at = kind_id; kinds && seen.insert(at).second;) {
      const Json* k = kinds->get(at);
      if (!k || !k->is_object()) return false;
      if (std::optional<bool> answer = look(*k, at)) return *answer;
      const std::string* base = string_of(k->get("kind"));
      if (!base) return false;
      at = *base;
    }
    return false;
  };
  // Whether the kind draws its label: its own `kindLabel`, else the nearest, as LibrarySet::kind
  // reads it.
  auto draws_kind_label = [&](const std::string& kind_id) {
    return nearest_up(kind_id, [](const Json& k, const std::string&) -> std::optional<bool> {
      if (const Json* v = k.get("kindLabel"); v && v->is_bool()) return v->as_bool();
      return std::nullopt;
    });
  };
  // The same in notation `n`, whose drawing of each kind on the way up is laid over it
  // (LibrarySet::kind_entry), so a drawing's kindLabel wins over the kind's own.
  auto draws_kind_label_in = [&](const Json& n, const std::string& kind_id) {
    const Json* drawings = n.get("kinds");
    return nearest_up(kind_id, [&](const Json& k, const std::string& at) -> std::optional<bool> {
      const Json* drawing = drawings && drawings->is_object() ? drawings->get(at) : nullptr;
      if (const Json* v = drawing && drawing->is_object() ? drawing->get("kindLabel") : nullptr; v && v->is_bool())
        return v->as_bool();
      if (const Json* v = k.get("kindLabel"); v && v->is_bool()) return v->as_bool();
      return std::nullopt;
    });
  };
  // Whether the kind, or a kind it is built on, declares the fact.
  auto declares_fact = [&](const std::string& kind_id, std::string_view fact) {
    return nearest_up(kind_id, [&](const Json& k, const std::string&) -> std::optional<bool> {
      const Json* facts = k.get("facts");
      if (facts && facts->is_object() && facts->get(fact)) return true;
      return std::nullopt;
    });
  };
  // Whether the kind, or a kind it is built on, has compartments.
  auto has_compartments = [&](const std::string& kind_id) {
    return nearest_up(kind_id, [](const Json& k, const std::string&) -> std::optional<bool> {
      if (const Json* v = k.get("compartments"); v && v->is_array() && !v->as_array().empty()) return true;
      return std::nullopt;
    });
  };
  // Whether the kind shows a stereotype: its own, else its base's (one step, as the renderer reads
  // it).
  auto has_stereotype = [&](const std::string& kind_id) {
    auto own = [&](const Json* k) {
      const std::string* v = k && k->is_object() ? string_of(k->get("stereotype")) : nullptr;
      return v && !v->empty();
    };
    const Json* k = kinds ? kinds->get(kind_id) : nullptr;
    if (own(k)) return true;
    const std::string* base = k && k->is_object() ? string_of(k->get("kind")) : nullptr;
    return base && *base != kind_id && own(kinds->get(*base));
  };
  // What the label line of the kind `kind_id`, which draws its label, takes the place of, reported
  // at `path` (the kind's, or a notation's drawing of it that turns the label on).
  auto check_label_line = [&](const std::string& kind_id, const std::string& path, bool in_notation) {
    auto at = [&](const char* key) { return in_notation ? path : path + "." + key; };
    const Json* own = kinds ? kinds->get(kind_id) : nullptr;
    // A label is a kind's own (LibrarySet::kind falls back to its id); an abstract kind is not drawn.
    const Json* abstract = own ? own->get("abstract") : nullptr;
    if (!(abstract && abstract->is_bool() && abstract->as_bool()) && !(own && truthy(own->get("label"))))
      warn("A kind that draws its label needs a label; without one its id is drawn, capitalised", at("label"));
    if (has_stereotype(kind_id))
      warn("A kind that draws its label shows no stereotype beside a written name: the label takes its place",
           at("stereotype"));
    if (has_compartments(kind_id))
      warn("A kind that draws its label does not draw it on an element with compartment lines", at("compartments"));
  };
  // A kind's drawing keys, in a kind (`whole` is the kind) or in a notation's drawing of it
  // (`whole` is the kind with the drawing laid over it, which the checks that need the whole kind
  // read).
  auto check_kind = [&](const Json& k, const Json& whole, const std::string& id, const std::string& path,
                        bool in_notation) {
    for (const char* key :
         {"label", "description", "category", "shape", "base", "kind", "fill", "stroke", "fontColor", "stereotype"})
      if (const Json* v = k.get(key); v && !v->is_null() && !v->is_string() && !(in_notation && kinds_own(key)))
        error(std::string(key) + " must be a string", path + "." + key);
    if (!in_notation) {
      // The kind it is built on: a built-in kind or another of this library's, as a shape names
      // the kind it draws.
      if (const std::string* built_on = string_of(k.get("kind")); built_on && !built_on->empty()) {
        const Json* own = kinds ? kinds->get(*built_on) : nullptr;
        if (*built_on == id) {
          error("A kind cannot be built on itself", path + ".kind");
        } else if (!truthy(own) && !kind_shape(*built_on)) {
          error("Kind \"" + *built_on + "\" is neither a built-in kind nor a kind of this library", path + ".kind");
        } else {
          // Up the library's own kinds: one that comes back here is a cycle.
          const Json* at = own;
          for (std::size_t steps = members(kinds).size(); at && at->is_object() && steps > 0; --steps) {
            const std::string* up = string_of(at->get("kind"));
            if (!up || up->empty()) break;
            if (*up == id) {
              error("Kind \"" + id + "\" is built on itself through \"" + *built_on + "\"", path + ".kind");
              break;
            }
            at = kinds->get(*up);
          }
        }
      }
    }
    if (const std::string* shape = string_of(k.get("shape"))) {
      if (shape->find(':') == std::string::npos) {
        if (!truthy(shapes ? shapes->get(*shape) : nullptr) && !truthy(composites ? composites->get(*shape) : nullptr))
          error("Shape \"" + *shape + "\" is not a shape or composite of this library" + dotted_ref_hint(*shape),
                path + ".shape");
      } else {
        std::string alias = shape->substr(0, shape->find(':'));
        bool known = false;
        for (const auto& [dep, _] : members(dependencies)) known = known || default_library_alias(dep) == alias;
        if (!known) warn("Shape \"" + *shape + "\" refers to a library that is not a dependency", path + ".shape");
      }
    } else if (!in_notation && !truthy(k.get("base")) && !truthy(k.get("kind"))) {
      warn("Kind has neither shape nor base; its elements draw as boxes", path);
    }
    for (const char* key : {"width", "height"})
      if (const Json* v = k.get(key); v && !v->is_null() && !(v->is_number() && v->as_number() > 0))
        error(std::string(key) + " must be a positive number", path + "." + key);
    if (truthy(k.get("width")) != truthy(k.get("height"))) error("width and height go together", path);
    // Outside a notation, `attached` and `hidden` are reported as a notation's drawing below.
    static constexpr std::array<std::string_view, 5> kFlags{"hideName", "kindLabel", "closed", "attached", "hidden"};
    for (std::string_view key : std::span(kFlags).first(in_notation ? 5 : 3))
      if (const Json* v = k.get(key); v && !v->is_null() && !v->is_bool() && !(in_notation && kinds_own(key)))
        error(std::string(key) + " must be true or false", path + "." + std::string(key));
    // A kind that draws its label: what the label line takes the place of. (A notation that turns
    // it on is checked with the notations.)
    if (!in_notation && draws_kind_label(id)) {
      check_label_line(id, path, false);
    }
    // Where a notation draws the kind's elements: the library's own drawing is the model's.
    if (!in_notation)
      for (const char* key : {"attached", "hidden", "keyArea"})
        if (const Json* v = k.get(key); v && !v->is_null())
          error("`" + std::string(key) + "` is a notation's drawing: set it under notations.<name>.kinds." + id,
                path + "." + key);
    // The rows that come first in a table, above a line: a fact its rows' kind declares.
    if (const Json* v = k.get("keyArea"); in_notation && v && !v->is_null()) {
      if (!v->is_string() || v->as_string().empty()) {
        error("keyArea is the fact whose rows go above the key line", path + ".keyArea");
      } else {
        if (const std::string* base = string_of(whole.get("base")); !base || *base != "table")
          warn("Only a kind on the base shape table draws a key area", path + ".keyArea");
        bool declared = false;
        for (const auto& [_, other] : members(m.get("kinds"))) {
          const Json* facts = other.is_object() ? other.get("facts") : nullptr;
          declared = declared || (facts && facts->is_object() && facts->get(v->as_string()));
        }
        if (!declared) warn("No kind of this library declares the fact \"" + v->as_string() + "\"", path + ".keyArea");
      }
    }
    check_fact_looks(k, whole, path, kElementKeys, "element");
    // A table's rows are elements inside it, and a row is one line of it: neither draws a
    // compartment. For a notation, when it is the notation that draws the kind as one.
    if (const Json* list = whole.get("compartments"); list && list->is_array() && !list->as_array().empty())
      if (const std::string* base = string_of(whole.get("base"));
          base && (*base == "table" || *base == "row") && (!in_notation || k.get("base")))
        warn("A kind drawn as a " + *base + " takes no compartment lines: " + table_parts(*base),
             path + (in_notation ? ".base" : ".compartments"));
    // What a row of the kind shows for a fact: `"marks": { "key": { "text": "PK" } }`.
    if (const Json* marks = k.get("marks"); marks && !marks->is_null()) {
      if (!marks->is_object()) error("marks must be an object of facts", path + ".marks");
      // An empty one clears the kind's marks (a notation that draws no row).
      else if (const std::string* base = string_of(whole.get("base"));
               !marks->as_object().empty() && (!base || *base != "row"))
        warn("Only a kind on the base shape row draws marks", path + ".marks");
      for (const auto& [fact, mark] : members(marks)) {
        const std::string at = path + ".marks." + fact;
        if (!mark.is_object()) {
          error("A mark is an object, with the text to show", at);
          continue;
        }
        if (const Json* text = mark.get("text"); text && !text->is_null() && !text->is_string())
          error("A mark's text must be a string", at + ".text");
        for (const auto& [key, _] : members(&mark))
          if (key != "text") warn("Unknown mark key \"" + key + "\"", at + "." + key);
        check_fact_name(whole, fact, at);
      }
    }
    if (const Json* v = k.get("abstract"); !in_notation && v && !v->is_null() && !v->is_bool())
      error("abstract must be true or false", path + ".abstract");
    if (const Json* v = k.get("on"); !in_notation && v && !v->is_null() && !v->is_bool())
      error("on must be true or false: whether its elements sit on another element", path + ".on");
    if (const Json* d = k.get("drawing"); d && !d->is_null()) {
      if (!d->is_object()) {
        error("A kind's drawing is an object of width, height, labelPosition, row and layers", path + ".drawing");
      } else {
        for (const char* key : {"width", "height"})
          if (const Json* v = d->get(key); !v || !(v->is_number() && v->as_number() > 0))
            error(std::string("A drawing's ") + key + " is a positive number", path + ".drawing." + key);
        const Json* layers = d->get("layers");
        if (!layers || !layers->is_array()) {
          error("A drawing's layers are an array of parts", path + ".drawing.layers");
        } else {
          for (std::size_t i = 0; i < layers->as_array().size(); ++i) {
            const Json& l = layers->as_array()[i];
            const std::string at = path + ".drawing.layers." + std::to_string(i);
            const std::string* part = l.is_object() ? string_of(l.get("part")) : nullptr;
            if (!part) {
              error("A layer names its part", at);
              continue;
            }
            // A name without a `{fact}` names one part; one with names a part per value.
            const auto open = part->find('{');
            if (open == std::string::npos) {
              if (!truthy(m.get("parts") ? m.get("parts")->get(*part) : nullptr))
                error("Part \"" + *part + "\" is not a part of this library", at + ".part");
            } else {
              const auto close = part->find('}', open);
              if (close == std::string::npos || close == open + 1 || part->find('{', open + 1) != std::string::npos)
                error("A part's name holds one {fact}: \"marker_{trigger}\"", at + ".part");
              else if (std::string fact = part->substr(open + 1, close - open - 1); !declares_fact(id, fact))
                error("\"" + fact + "\" is not a fact of this kind or of the kinds it is built on", at + ".part");
            }
            for (const auto& [fact, values] : members(l.get("if"))) {
              if (!declares_fact(id, fact))
                error("\"" + fact + "\" is not a fact of this kind or of the kinds it is built on", at + ".if." + fact);
              const bool ok = values.is_string() || (values.is_array() && std::ranges::all_of(values.as_array(), [](const Json& v) {
                                                       return v.is_string();
                                                     }));
              if (!ok) error("A layer's if is a value or a list of values", at + ".if." + fact);
            }
            for (const auto& [key, value] : members(l.get("unlessStyle"))) {
              if (!kElementKeys.contains(key))
                error("Unknown element style key \"" + key + "\"", at + ".unlessStyle." + key);
              // As a kind's `style` writes it: an on/off key is "1" or "0".
              if (!value.is_string())
                error("A style value is a string", at + ".unlessStyle." + key);
              else if (boolean_style_key(key) && value.as_string() != "0" && value.as_string() != "1")
                error("\"" + key + "\" is on or off: write \"1\" or \"0\", as in a kind's style",
                      at + ".unlessStyle." + key);
            }
          }
        }
      }
    }
    if (const Json* owns = k.get("owns"); !in_notation && owns && !owns->is_null()) {
      if (!owns->is_array()) error("owns must be a list of this library's kinds", path + ".owns");
      else
        for (const Json& o : owns->as_array())
          if (!o.is_string() || !truthy(m.get("kinds")->get(o.as_string())))
            error("owns names \"" + js_string(&o) + "\", which is not a kind of this library", path + ".owns");
    }
    check_style(k.get("style"), path, kElementKeys, "A kind's", "element");
  };
  for (const auto& [id, k] : members(m.get("kinds"))) {
    std::string path = "kinds." + id;
    if (!kShapeId.test(id)) error("Kind name \"" + id + "\" is not an identifier", path);
    if (!truthy(&k) || !k.is_object()) {
      error("A kind is an object", path);
      continue;
    }
    check_kind(k, k, id, path, false);
    check_facts(k.get("facts"), path);
    // `name "text"` is a compartment's line or a text fact by what the kind declares, with the
    // kinds it is built on: never both. Reported on the kind that declares the second of the two.
    {
      std::set<std::string, std::less<>> facts_above, compartments_above;
      const Json* at = &k;
      for (std::size_t steps = kinds && kinds->is_object() ? members(kinds).size() : 0; steps > 0; --steps) {
        const std::string* up = string_of(at->get("kind"));
        const Json* parent = up ? kinds->get(*up) : nullptr;
        if (!parent || !parent->is_object() || parent == &k || parent == at) break;
        for (const auto& [fact, _] : members(parent->get("facts"))) facts_above.insert(fact);
        if (const Json* theirs = parent->get("compartments"); theirs && theirs->is_array())
          for (const Json& e : theirs->as_array())
            if (const std::string* n = compartment_entry_name(e)) compartments_above.insert(*n);
        at = parent;
      }
      const Json* facts = k.get("facts");
      if (const Json* list = k.get("compartments"); list && list->is_array())
        for (std::size_t i = 0; i < list->as_array().size(); ++i)
          if (const std::string* word = compartment_entry_name(list->as_array()[i]);
              word && ((facts && facts->is_object() && facts->get(*word)) || facts_above.contains(*word)))
            error("\"" + *word + "\" is a fact of the kind, so it cannot name a compartment too",
                  path + ".compartments." + std::to_string(i));
      for (const auto& [fact, _] : members(facts))
        if (compartments_above.contains(fact))
          error("\"" + fact + "\" is a compartment of the kind it is built on, so it cannot name a fact too",
                path + ".facts." + fact);
    }
    // A compartment the kinds it is built on already declare, warned about once and naming the
    // direct base, as the lowering does for a document's kind. Bounded by the number of kinds, so
    // a cycle ends.
    if (const Json* list = k.get("compartments"); list && list->is_array() && kinds && kinds->is_object()) {
      std::set<std::string, std::less<>> inherited;
      const Json* at = &k;
      for (std::size_t steps = members(kinds).size(); steps > 0; --steps) {
        const std::string* up = string_of(at->get("kind"));
        const Json* parent = up ? kinds->get(*up) : nullptr;
        // parent == at: a kind built on its own name, an error reported above.
        if (!parent || !parent->is_object() || parent == &k || parent == at) break;
        if (const Json* theirs = parent->get("compartments"); theirs && theirs->is_array())
          for (const Json& e : theirs->as_array())
            if (const std::string* n = compartment_entry_name(e)) inherited.insert(*n);
        at = parent;
      }
      const std::string* base = string_of(k.get("kind"));
      for (std::size_t i = 0; base && i < list->as_array().size(); ++i)
        if (const std::string* entry = compartment_entry_name(list->as_array()[i]); entry && inherited.contains(*entry))
          warn("Compartment \"" + *entry + "\" is already declared by \"" + *base +
                   "\"; remove it here",
               path + ".compartments." + std::to_string(i));
    }
    if (const Json* list = k.get("compartments"); list && !list->is_null()) {
      if (!list->is_array()) {
        error("compartments must be a list", path + ".compartments");
        continue;
      }
      std::set<std::string, std::less<>> names;
      bool corner = false;
      for (std::size_t i = 0; i < list->as_array().size(); ++i) {
        const Json& entry = list->as_array()[i];
        const std::string at = path + ".compartments." + std::to_string(i);
        const std::string* compartment = compartment_entry_name(entry);
        if (!compartment) {
          error("A compartment is a name or an object with a name", at);
          continue;
        }
        if (kElementKeys.contains(*compartment))
          error("\"" + *compartment + "\" is a style key, so it cannot name a compartment", at);
        else if (!is_compartment_name(*compartment))
          error("\"" + *compartment +
                    "\" cannot name a compartment: it is not an identifier, or it is a word of the language",
                at);
        else if (!names.insert(*compartment).second)
          error("Compartment \"" + *compartment + "\" is listed twice", at);
        if (!entry.is_object()) continue;
        if (const Json* v = entry.get("title"); v && !v->is_null() && !v->is_string())
          error("title must be a string", at + ".title");
        if (const Json* v = entry.get("keepEmpty"); v && !v->is_null() && !v->is_bool())
          error("keepEmpty must be true or false", at + ".keepEmpty");
        if (const Json* v = entry.get("placement"); v && !v->is_null()) {
          if (!(v->is_string() && v->as_string() == "corner"))
            error("placement must be \"corner\", or left out for a compartment under the name", at + ".placement");
          else if (std::exchange(corner, true))
            error("Only one compartment goes in the corner", at + ".placement");
        }
      }
    }
  }
  // What each end's multiplicity draws: an object of `arrow`, `fill` and `text`
  // (`{ "arrow": "oval", "text": "P" }`). `endArrows` at both ends, `sourceArrows` at the source
  // end over them.
  auto check_end_arrows = [&](const Json& r, const std::string& path) {
    for (const char* group : {"endArrows", "sourceArrows"}) {
      const Json* arrows = r.get(group);
      if (!arrows || arrows->is_null()) continue;
      const std::string at = path + "." + group;
      if (!arrows->is_object()) error(std::string(group) + " must be an object of multiplicities", at);
      for (const auto& [multiplicity, arrow] : members(arrows)) {
        if (arrow.is_string()) {
          error("An end arrow is an object: { \"arrow\": \"" + arrow.as_string() + "\" }", at + "." + multiplicity);
          continue;
        }
        if (!arrow.is_object()) {
          error("An end arrow is an object of arrow, fill and text", at + "." + multiplicity);
          continue;
        }
        if (!arrow.get("arrow") && !arrow.get("text"))
          warn("An end arrow without arrow or text changes nothing", at + "." + multiplicity);
        if (arrow.get("fill") && !arrow.get("arrow")) error("fill goes with an arrow", at + "." + multiplicity + ".fill");
        for (const auto& [key, v] : arrow.as_object()) {
          const std::string in = at + "." + multiplicity + "." + key;
          if (key == "arrow" || key == "text") {
            if (!v.is_string() || (key == "arrow" && v.as_string().empty()))
              error(key == "arrow" ? "arrow is the name of an arrowhead" : "text must be a string", in);
          } else if (key == "fill") {
            if (!v.is_bool()) error("fill must be true or false", in);
          } else {
            warn("Unknown end arrow key \"" + key + "\" (an end arrow has arrow, fill and text)", in);
          }
        }
      }
    }
  };
  // The keys a relationship kind's drawing takes besides its style and fact looks, in the kind or
  // in a notation's drawing of it: Chen's participation, a line drawn as a node, a nested source.
  auto check_line_drawing = [&](const Json& r, const std::string& path) {
    for (const char* key : {"participation", "nest"})
      if (const Json* v = r.get(key); v && !v->is_null() && !v->is_bool())
        error(std::string(key) + " must be true or false", path + "." + key);
    if (const Json* node = r.get("node"); node && !node->is_null()) {
      const std::string* kind = string_of(node);
      const Json* library_kinds = m.get("kinds");
      if (!kind || !truthy(library_kinds && library_kinds->is_object() ? library_kinds->get(*kind) : nullptr)) {
        std::string names;
        for (const auto& [kind_name, _] : members(library_kinds)) names += (names.empty() ? "" : ", ") + kind_name;
        error("node is a kind of this library, whose drawing in the notation the line takes (" + names +
                  "); its look goes under the notation's kinds",
              path + ".node");
      }
    }
  };
  for (const auto& [id, r] : members(m.get("relationships"))) {
    std::string path = "relationships." + id;
    if (!kShapeId.test(id)) error("Relationship kind name \"" + id + "\" is not an identifier", path);
    if (!r.is_object()) {
      error("A relationship kind is an object", path);
      continue;
    }
    for (const char* key : {"label", "description", "twoWay"})
      if (const Json* v = r.get(key); v && !v->is_null() && !v->is_string())
        error(std::string(key) + " must be a string", path + "." + key);
    // `twoWay` is a fact clause of this kind: `towards both`.
    if (const std::string* two = string_of(r.get("twoWay"))) {
      const auto space = two->find(' ');
      const std::string fact = two->substr(0, space);
      const std::string value = space == std::string::npos ? std::string() : two->substr(space + 1);
      const Json* facts = r.get("facts");
      const Json* spec = facts && facts->is_object() ? facts->get(fact) : nullptr;
      const Json* values = spec ? spec->get("values") : nullptr;
      const bool ok = values && values->is_array() &&
                      std::ranges::any_of(values->as_array(), [&](const Json& v) { return v.is_string() && v.as_string() == value; });
      if (!ok) error("twoWay is a fact of this relationship kind and one of its values: \"towards both\"", path + ".twoWay");
    }
    check_style(r.get("style"), path, kLineKeys, "A relationship kind's", "relationship");
    // The arrowhead each end's multiplicity draws (`"endArrows": { "1..*": { "arrow": "ERoneToMany" } }`), and
    // the look a fact gives the line when it holds (`"factStyles": { "identifying": { … } }`).
    check_end_arrows(r, path);
    // The end that counts the relationship an entity takes part in (`"participationEnd": "target"`).
    if (const Json* end = r.get("participationEnd"); end && !end->is_null() &&
        (!end->is_string() || (end->as_string() != "source" && end->as_string() != "target")))
      error("participationEnd is \"source\" or \"target\"", path + ".participationEnd");
    check_fact_looks(r, r, path, kLineKeys, "relationship");
    for (const char* key : {"participation", "node", "nest"})
      if (const Json* v = r.get(key); v && !v->is_null())
        error("`" + std::string(key) + "` is a notation's drawing: set it under notations.<name>.relationships." + id,
              path + "." + key);
    // A fact its target is drawn as stating when the line's fact holds
    // (`"targetFacts": { "identifying": "weak" }`).
    if (const Json* facts = r.get("targetFacts"); facts && !facts->is_null()) {
      if (!facts->is_object()) error("targetFacts is an object: the line's fact, then the target's", path + ".targetFacts");
      for (const auto& [fact, target] : members(facts)) {
        const std::string at = path + ".targetFacts." + fact;
        if (!target.is_string() || target.as_string().empty()) error("The target's fact is a name", at);
        check_fact_name(r, fact, at);
      }
    }
    // What a line drawn on the canvas between kinds of elements becomes:
    // `"connects": [{ "source": ["entity"], "target": ["relationship"] }]`.
    if (const Json* connects = r.get("connects"); connects && !connects->is_null()) {
      if (!connects->is_array()) {
        error("connects is a list of pairs of kinds, each with a source, a target or both", path + ".connects");
      } else {
        for (std::size_t i = 0; i < connects->as_array().size(); ++i) {
          const Json& pair = connects->as_array()[i];
          const std::string at = path + ".connects[" + std::to_string(i) + "]";
          if (!pair.is_object()) {
            error("A pair of connects is an object with a source, a target or both", at);
            continue;
          }
          bool sided = false;
          for (const auto& [side, list] : members(&pair)) {
            if (side != "source" && side != "target") {
              warn("Unknown connects key \"" + side + "\"", at + "." + side);
              continue;
            }
            if (!list.is_array() || list.as_array().empty()) {
              error("A side of connects is a list of this library's kinds", at + "." + side);
              continue;
            }
            sided = true;
            for (const auto& kind : list.as_array()) {
              if (!kind.is_string() || !kinds || !kinds->is_object() || !kinds->get(kind.as_string()))
                error("connects names a kind of this library, not " + (kind.is_string() ? "\"" + kind.as_string() + "\"" : std::string("a value like this")),
                      at + "." + side);
            }
          }
          if (!sided) error("A pair of connects has a source, a target or both", at);
        }
      }
    }
    // The ends the kind presets (`composes` is `associates` with a composite source).
    if (const Json* ends = r.get("ends"); ends && !ends->is_null()) {
      if (!ends->is_object()) {
        error("ends must be an object with source and target", path + ".ends");
      } else {
        for (const auto& [side, end] : members(ends)) {
          if (side != "source" && side != "target") {
            error("An end is source or target, not \"" + side + "\"", path + ".ends." + side);
            continue;
          }
          if (auto read = relationship_end_from_json(end); !read)
            error(read.error().message, path + ".ends." + side);
          else
            for (const auto& [key, _] : members(&end))
              if (key != "role" && key != "multiplicity" && key != "navigable" && key != "aggregation" &&
                  key != "owned" && key != "qualifiers")
                warn("Unknown end fact \"" + key + "\"", path + ".ends." + side + "." + key);
        }
      }
    }
    check_facts(r.get("facts"), path);
  }
  if (const Json* plain = m.get("plainRelationship"); plain && !plain->is_null()) {
    if (!plain->is_object())
      error("plainRelationship is an object with facts", "plainRelationship");
    else
      check_facts(plain->get("facts"), "plainRelationship");
  }
  // A notation draws the library's own kinds and relationship kinds another way.
  if (const Json* notations = m.get("notations"); notations && !notations->is_null() && !notations->is_object())
    error("notations must be an object", "notations");
  for (const auto& [id, n] : members(m.get("notations"))) {
    std::string path = "notations." + id;
    if (!kShapeId.test(id)) error("Notation name \"" + id + "\" is not an identifier", path);
    if (!n.is_object()) {
      error("A notation is an object", path);
      continue;
    }
    // Each kind that draws its label only in this notation, whether its own drawing or one of a
    // kind it is built on turns it on.
    for (const auto& [kind_id, _] : members(kinds))
      if (draws_kind_label_in(n, kind_id) && !draws_kind_label(kind_id))
        check_label_line(kind_id, path + ".kinds." + kind_id, true);
    for (const char* key : {"label", "description"})
      if (const Json* v = n.get(key); v && !v->is_null() && !v->is_string())
        error(std::string(key) + " must be a string", path + "." + key);
    for (const auto& [key, _] : n.as_object())
      if (key != "label" && key != "description" && key != "kinds" && key != "relationships")
        warn("Unknown notation key \"" + key + "\" (a notation has label, description, kinds and relationships)",
             path + "." + key);
    for (const char* group : {"kinds", "relationships"}) {
      const Json* own = m.get(group);
      if (const Json* v = n.get(group); v && !v->is_null() && !v->is_object())
        error(std::string(group) + " must be an object", path + "." + group);
      for (const auto& [kind, entry] : members(n.get(group))) {
        std::string at = path + "." + group + "." + kind;
        const bool line = std::string_view(group) == "relationships";
        if (!truthy(own && own->is_object() ? own->get(kind) : nullptr)) {
          error(std::string(line ? "Relationship kind" : "Kind") + " \"" + kind +
                    "\" is not one of this library's; a notation draws the library's own",
                at);
          continue;
        }
        if (!entry.is_object()) {
          error("A notation's drawing of a kind is an object", at);
          continue;
        }
        // The kind with the drawing laid over it, as kind() and relationship_kind() draw it.
        // Keys a notation may not set are reported, and left out of it.
        const Json whole = laid_over(*own->get(kind), entry, line ? relationship_kinds_own : kinds_own);
        // A null would clear the kind's key; a drawing leaves out what it keeps. (A null style
        // value is reported by check_style.)
        for (const auto& [key, value] : entry.as_object())
          if (value.is_null() && !(line ? relationship_kinds_own : kinds_own)(key))
            error("A notation's `" + key + "` cannot be null: leave it out to keep the kind's own", at + "." + key);
        if (line) {
          for (const auto& [key, _] : entry.as_object()) {
            if (relationship_kinds_own(key))
              error("`" + key + "` belongs to the relationship kind, not a notation", at + "." + key);
            else if (key != "style" && key != "endArrows" && key != "sourceArrows" && key != "factStyles" &&
                     key != "participation" && key != "node" && key != "nest")
              error("A notation's drawing of a relationship kind takes style, endArrows, sourceArrows, factStyles, "
                    "participation, node and nest",
                    at + "." + key);
          }
          check_style(entry.get("style"), at, kLineKeys, "A notation's", "relationship");
          check_end_arrows(entry, at);
          check_fact_looks(entry, whole, at, kLineKeys, "relationship");
          check_line_drawing(entry, at);
        } else {
          for (std::string_view key : kKindsOwn)
            if (entry.get(key))
              error(key == "kind" ? std::string("`kind` (what it is built on) belongs to the kind, not a notation")
                                  : "`" + std::string(key) + "` belongs to the kind, not a notation",
                    at + "." + std::string(key));
          check_kind(entry, whole, kind, at, true);
        }
      }
    }
  }
  for (const auto& [id, p] : members(m.get("parts"))) {
    if (!kShapeId.test(id)) error("Part name \"" + id + "\" is not an identifier", "parts." + id);
    if (!p.is_object() || !string_of(p.get("svg"))) error("A part is an object with svg", "parts." + id);
  }
  if (const Json* renamed = m.get("renamed"); renamed && !renamed->is_null()) {
    if (!renamed->is_object()) error("renamed is an object of kinds and relationships", "renamed");
    for (const char* group : {"kinds", "relationships"})
      for (const auto& [id, now] : members(renamed->get(group)))
        if (!now.is_string()) error("What a renamed kind is now written as is a string", std::string("renamed.") + group + "." + id);
  }
  for (const auto& [id, f] : members(fragments)) {
    if (!kShapeId.test(id)) error("Fragment name \"" + id + "\" is not an identifier", "fragments." + id);
    if (!string_of(f.get("text"))) error("A fragment needs text", "fragments." + id);
  }
  for (const auto& [dep, range] : members(dependencies)) {
    if (!is_library_name(dep)) error("Dependency \"" + dep + "\" is not a library name", "dependencies." + dep);
    const std::string* r = string_of(&range);
    if (!r || !is_valid_range(*r))
      error("\"" + js_string(&range) + "\" is not a version range", "dependencies." + dep);
  }
  return issues;
}

std::string expand_fragment(const Json& fragment, const std::map<std::string, std::string, std::less<>>& values,
                            const std::string& alias) {
  std::map<std::string, std::string, std::less<>> defaults;
  const Json* params = fragment.get("params");
  if (params && params->is_array())
    for (const auto& p : params->as_array()) {
      std::string name = js_string(p.get("name"));
      const Json* d = p.get("default");
      defaults[name] = d && !d->is_null() ? js_string(d) : name;
    }
  static const Regex kPlaceholder("\\$\\{(\\w+)\\}", "g");
  const std::string* text = string_of(fragment.get("text"));
  return kPlaceholder.replace(
      text ? *text : std::string(),
      [&](const js::Match& m) -> std::string {
        std::string name = m.str(1);
        if (name == "alias") return alias;
        if (auto it = values.find(name); it != values.end()) return it->second;
        if (auto it = defaults.find(name); it != defaults.end()) return it->second;
        return m.str(0);
      },
      true);
}

std::vector<ManifestIssue> validate_fragments(const Json& bundle, const std::string& alias) {
  std::vector<ManifestIssue> issues;
  for (const auto& [id, f] : members(bundle.get("fragments"))) {
    std::string text = expand_fragment(f, {}, alias);
    auto result = dsl::parse("model {\n" + text + "\n}\n");
    for (const auto& d : result.diagnostics)
      if (d.severity == dsl::Severity::Error)
        issues.push_back({true, "Fragment does not parse: " + d.message + " (line " + std::to_string(d.line - 1) + ")",
                          "fragments." + id});
  }
  return issues;
}

const char* to_string(LicenseStatus status) {
  switch (status) {
    case LicenseStatus::Allowed: return "allowed";
    case LicenseStatus::Restricted: return "restricted";
    case LicenseStatus::Disallowed: return "disallowed";
    case LicenseStatus::Unknown: return "unknown";
  }
  return "unknown";
}

const std::vector<std::string>& allowed_licenses() {
  static const std::vector<std::string> kAllowed{"MIT",          "MIT-0", "Apache-2.0", "BSD-2-Clause", "BSD-3-Clause",
                                                 "ISC",          "0BSD",  "CC0-1.0",    "CC-BY-4.0",    "Unlicense"};
  return kAllowed;
}

LicenseCheck check_license(const Json& m) {
  const std::string* license = string_of(m.get("license"));
  std::string expr = license ? js_trimmed(*license) : "";
  if (expr.empty()) return {LicenseStatus::Unknown, "No licence"};
  static const Regex kUnlicensed("^UNLICENSED$", "i");
  const Json* source = m.get("source");
  const std::string* kind = source ? string_of(source->get("kind")) : nullptr;
  if (kind && *kind == "original" && kUnlicensed.test(expr))
    return {LicenseStatus::Allowed, "Original work of this project"};
  // The vendor exceptions: Google and AWS publish their cloud icons for diagrams with no licence of
  // their own, and the built-in gcp and aws libraries ship them as published (their NOTICE files,
  // docs/decisions/the-gcp-library.md, docs/decisions/the-aws-library.md). Only a manifest that
  // names that library and the vendor's page, without extra terms.
  struct VendorIcons {
    std::string_view license, library, url, reason;
  };
  static constexpr VendorIcons kVendorIcons[] = {
      {"LicenseRef-AWS-Architecture-Icons", "aws", "https://aws.amazon.com/architecture/icons/",
       "AWS's architecture icons, as AWS publishes them for diagrams"},
      {"LicenseRef-Google-Cloud-Icons", "gcp", "https://cloud.google.com/icons",
       "Google's Google Cloud icons, as Google publishes them for diagrams"},
  };
  const std::string* vendor_notes = string_of(m.get("licenseNotes"));
  if (source && (!vendor_notes || js_trim(*vendor_notes).empty())) {
    const std::string name = js_string(m.get("name")), url = js_string(source->get("url"));
    for (const VendorIcons& v : kVendorIcons)
      if (expr == v.license && name == v.library && url == v.url) return {LicenseStatus::Allowed, std::string(v.reason)};
  }
  static const Regex kParens("[()]", "g");
  static const Regex kOr("\\s+OR\\s+", "i");
  static const Regex kAnd("\\s+AND\\s+", "i");
  static const Regex kPlus("\\+$");
  std::vector<std::vector<std::string>> alternatives;
  for (const auto& alt : kOr.split(kParens.replace(expr, " ", true))) {
    std::vector<std::string> ids;
    for (const auto& x : kAnd.split(alt)) ids.push_back(kPlus.replace(js_trimmed(x), "", false));
    alternatives.push_back(std::move(ids));
  }
  auto ok = [](const std::string& id) {
    std::string lower = js::to_lower(id);
    return std::any_of(allowed_licenses().begin(), allowed_licenses().end(),
                       [&](const std::string& a) { return js::to_lower(a) == lower; });
  };
  if (std::any_of(alternatives.begin(), alternatives.end(),
                  [&](const auto& alt) { return std::all_of(alt.begin(), alt.end(), ok); })) {
    const std::string* notes = string_of(m.get("licenseNotes"));
    if (notes && !js_trim(*notes).empty())
      return {LicenseStatus::Restricted, expr + " with extra terms: " + js_trimmed(*notes)};
    return {LicenseStatus::Allowed, expr};
  }
  static const Regex kDisallowed("^(CC-BY(-SA)?-NC|CC-BY(-NC)?-ND|GPL|AGPL|LGPL|SSPL|BUSL|proprietary)", "i");
  if (std::all_of(alternatives.begin(), alternatives.end(), [&](const auto& alt) {
        return std::any_of(alt.begin(), alt.end(), [&](const std::string& id) { return kDisallowed.test(id); });
      }))
    return {LicenseStatus::Disallowed, expr + " is not a licence libraries can ship under"};
  return {LicenseStatus::Unknown, expr + " is not on the allow-list"};
}

// ── drawings ──────────────────────────────────────────────────────────────────────────────────

namespace {

/// Drawings already sanitised, by id prefix and source text, in two generations: when the young
/// one fills it becomes the old one, and a drawing found in the old one moves to the young. A
/// working set up to the budget then stays cached however often a palette cycles through it.
class DrawingCache {
 public:
  using Key = std::pair<std::string_view, std::string_view>;  ///< prefix, source

  std::optional<std::string> find(Key key) {
    std::lock_guard lock(mutex_);
    if (auto it = young_.find(key); it != young_.end()) return value(it->first, it->second);
    auto it = old_.find(key);
    if (it == old_.end()) return std::nullopt;
    auto node = old_.extract(it);
    std::string clean = value(node.key(), node.mapped());
    make_room(cost(node.key(), node.mapped()));
    bytes_ += cost(node.key(), node.mapped());
    young_.insert(std::move(node));
    return clean;
  }
  void add(Key key, const std::string& clean) {
    std::lock_guard lock(mutex_);
    // Most drawings (every one without ids) come out as they went in: those keep no copy.
    std::optional<std::string> stored;
    if (clean != key.second) stored = clean;
    Owned owned(key.first, key.second);
    std::size_t size = cost(owned, stored);
    make_room(size);
    if (young_.try_emplace(std::move(owned), std::move(stored)).second) bytes_ += size;
  }

 private:
  /// Bytes of keys and results per generation: room for the drawings of every library a
  /// document is likely to use at once (the largest draw.io set is about 2 MB).
  static constexpr std::size_t kBudget = 16u << 20;
  using Owned = std::pair<std::string, std::string>;
  /// The sanitised drawing; nullopt when it is the source itself.
  using Stored = std::optional<std::string>;
  struct Hash {
    using is_transparent = void;
    std::size_t operator()(Key k) const {
      std::size_t h = std::hash<std::string_view>{}(k.first);
      std::size_t g = std::hash<std::string_view>{}(k.second);
      return h ^ (g + static_cast<std::size_t>(0x9e3779b97f4a7c15ull) + (h << 6) + (h >> 2));
    }
    std::size_t operator()(const Owned& k) const { return (*this)(Key(k.first, k.second)); }
  };
  struct Equal {
    using is_transparent = void;
    static Key view(const Owned& k) { return {k.first, k.second}; }
    static Key view(Key k) { return k; }
    template <class A, class B>
    bool operator()(const A& a, const B& b) const {
      return view(a) == view(b);
    }
  };
  using Map = std::unordered_map<Owned, Stored, Hash, Equal>;

  static std::string value(const Owned& key, const Stored& stored) { return stored ? *stored : key.second; }
  static std::size_t cost(const Owned& key, const Stored& stored) {
    return key.first.size() + key.second.size() + (stored ? stored->size() : 0);
  }
  void make_room(std::size_t size) {
    if (bytes_ + size <= kBudget) return;
    old_ = std::move(young_);
    young_ = Map();
    bytes_ = 0;
  }

  std::mutex mutex_;
  Map young_, old_;
  std::size_t bytes_ = 0;
};

/// A shape's drawing as it may be inlined into a page. `lib build` sanitises drawings, but a
/// bundle from disk, `lib add` or the web app's `addLibrary` was built by whoever made it, so
/// every drawing is sanitised again on its way out, its ids prefixed so they cannot take over the
/// page's own (markers, other drawings). Drawings come back on every render, so the results are
/// cached; sanitising itself runs outside the lock.
std::string safe_drawing(std::string_view svg, std::string_view prefix) {
  static DrawingCache cache;
  if (auto hit = cache.find({prefix, svg})) return std::move(*hit);
  std::string clean = sanitize_svg_body(svg, prefix);
  cache.add({prefix, svg}, clean);
  return clean;
}

/// `lib-<alias>-<shape>-`, kept to letters, digits and `_xx` codes, which ids and `url(#…)` take as
/// they are.
std::string drawing_prefix(std::string_view alias, std::string_view id) {
  std::string out = "lib-";
  for (std::string_view part : {alias, id}) {
    for (char c : part)
      if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
        out += c;
      } else {  // `_` and its hex code, so `a.b` and `a_b` stay apart
        constexpr char kHex[] = "0123456789abcdef";
        auto u = static_cast<unsigned char>(c);
        out += '_';
        out += kHex[u >> 4];
        out += kHex[u & 15];
      }
    out += '-';
  }
  return out;
}

/// A library's recolourable colour: `#rgb` to `#rrggbbaa` or a colour name. Anything else could
/// match across the drawing's markup when the renderer swaps colours as text.
bool plain_color(std::string_view c) {
  auto letter = [](char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); };
  auto hex = [](char ch) { return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'); };
  if (c.empty()) return false;
  if (c[0] != '#') return std::all_of(c.begin(), c.end(), letter);
  std::size_t digits = c.size() - 1;
  return (digits == 3 || digits == 4 || digits == 6 || digits == 8) && std::all_of(c.begin() + 1, c.end(), hex);
}

}  // namespace

// ── bundles ────────────────────────────────────────────────────────────────────────────────────

std::optional<SvgArt> sanitize_svg(std::string_view svg, const std::string& id_prefix) {
  auto clean = sanitize_svg_markup(svg, id_prefix);
  if (!clean) return std::nullopt;
  auto attr = [&](std::string_view name) -> std::optional<std::string> {
    for (const auto& [k, v] : clean->root_attributes)
      if (js::to_lower(k) == js::to_lower(name)) return v;
    return std::nullopt;
  };
  double w = parse_float(attr("width").value_or(""));
  double h = parse_float(attr("height").value_or(""));
  std::optional<std::string> view_box = attr("viewBox");
  if (!view_box && w > 0 && h > 0) view_box = "0 0 " + js_number_string(w) + " " + js_number_string(h);
  if (!view_box) return std::nullopt;
  static const Regex kSeparators("[\\s,]+");
  auto parts = kSeparators.split(*view_box);
  double vw = parts.size() > 2 ? js_to_number(parts[2]) : 0;
  double vh = parts.size() > 3 ? js_to_number(parts[3]) : 0;
  return SvgArt{std::move(clean->body), *view_box, w > 0 ? w : vw, h > 0 ? h : vh};
}

BuildResult build_bundle(const Json& manifest, const FileReader& read) {
  BuildResult result;
  result.issues = validate_manifest(manifest);
  auto has_error = [&] {
    return std::any_of(result.issues.begin(), result.issues.end(), [](const ManifestIssue& i) { return i.error; });
  };
  if (has_error()) return result;
  static const Regex kNonName("[^a-z0-9]+", "gi");
  static const Regex kSvgTag("<svg\\b", "i");
  static const Regex kDrawFile("\\.draw$");
  static const Regex kTrailingSpace("\\s+$");
  std::string prefix = kNonName.replace(js_string(manifest.get("name")), "-", true) + "-";
  Json shapes = Json::object();
  for (const auto& [id, s] : members(manifest.get("shapes"))) {
    Json entry = s;
    const std::string* svg = string_of(s.get("svg"));
    if (svg && !svg->empty()) {
      std::optional<std::string> text;
      if (kSvgTag.test(*svg)) text = *svg;
      else if (!js_trim(*svg).empty() && js_trim(*svg).front() == '<') {
        const std::string* vb = string_of(s.get("viewBox"));
        text = "<svg viewBox=\"" + (vb ? *vb : std::string("0 0 48 48")) + "\">" + *svg + "</svg>";
      } else {
        text = read(*svg);
      }
      if (!text) {
        result.issues.push_back({true, "Cannot read " + *svg, "shapes." + id + ".svg"});
        continue;
      }
      auto art = sanitize_svg(*text, prefix + id + "-");
      if (!art) {
        result.issues.push_back({true, "Not an SVG with a viewBox or size", "shapes." + id + ".svg"});
        continue;
      }
      entry = s;
      entry.set("svg", art->body);
      entry.set("viewBox", art->view_box);
      const Json* sw = s.get("width");
      const Json* sh = s.get("height");
      entry.set("width", sw && !sw->is_null() ? *sw : Json(art->width != 0 && !std::isnan(art->width) ? art->width : 48.0));
      entry.set("height", sh && !sh->is_null() ? *sh : Json(art->height != 0 && !std::isnan(art->height) ? art->height : 48.0));
    }
    shapes.set(id, entry);
  }
  // A kind's drawing's parts, read and sanitised as shapes are.
  Json parts = Json::object();
  for (const auto& [id, p] : members(manifest.get("parts"))) {
    const std::string* svg = string_of(p.get("svg"));
    std::optional<std::string> text;
    if (svg && kSvgTag.test(*svg)) text = *svg;
    else if (svg && !svg->empty()) text = read(*svg);
    if (!text) {
      result.issues.push_back({true, "Cannot read " + (svg ? *svg : std::string("the part")), "parts." + id + ".svg"});
      continue;
    }
    auto art = sanitize_svg(*text, prefix + "part-" + id + "-");
    if (!art) {
      result.issues.push_back({true, "Not an SVG with a viewBox or size", "parts." + id + ".svg"});
      continue;
    }
    Json entry = Json::object();
    entry.set("svg", art->body);
    entry.set("viewBox", art->view_box);
    parts.set(id, entry);
  }
  Json fragments = Json::object();
  for (const auto& [id, f] : members(manifest.get("fragments"))) {
    std::string raw = js_string(f.get("text"));
    std::string path = js_trimmed(raw);
    std::optional<std::string> text = kDrawFile.test(path) ? read(path) : std::optional<std::string>(raw);
    if (!text) {
      result.issues.push_back({true, "Cannot read " + raw, "fragments." + id + ".text"});
      continue;
    }
    Json entry = f;
    entry.set("text", kTrailingSpace.replace(*text, "", false));
    fragments.set(id, entry);
  }
  Json bundle(Json::Object{{"format", Json("diadraw-library")}, {"formatVersion", Json(1)}});
  for (const auto& [k, v] : manifest.as_object()) bundle.set(k, v);
  if (truthy(manifest.get("shapes"))) bundle.set("shapes", shapes);
  if (truthy(manifest.get("fragments"))) bundle.set("fragments", fragments);
  if (truthy(manifest.get("parts"))) bundle.set("parts", parts);
  for (auto& i : validate_fragments(bundle)) result.issues.push_back(std::move(i));
  LicenseCheck license = check_license(manifest);
  if (license.status == LicenseStatus::Disallowed) result.issues.push_back({true, license.reason, "license"});
  else if (license.status != LicenseStatus::Allowed)
    result.issues.push_back({false,
                             std::string("Licence ") + to_string(license.status) + ": " + license.reason +
                                 ". Fine for local use; not for shipping with DiaDraw.",
                             "license"});
  if (!has_error()) result.bundle = std::move(bundle);
  return result;
}

std::optional<Json> parse_bundle(std::string_view text) {
  auto value = Json::parse(text);
  if (!value || !value->is_object()) return std::nullopt;
  const std::string* format = string_of(value->get("format"));
  const Json* version = value->get("formatVersion");
  if (!format || *format != "diadraw-library" || !version || !version->is_number() || version->as_number() != 1)
    return std::nullopt;
  // A theme with errors (one written in an older form) leaves the rest of the library usable:
  // LibrarySet::theme_problem reports it where a document picks it.
  auto issues = validate_manifest(*value);
  if (std::any_of(issues.begin(), issues.end(), [](const ManifestIssue& i) {
        return i.error && !(i.path && i.path->starts_with("themes."));
      }))
    return std::nullopt;
  return std::move(*value);
}

std::string serialize_bundle(const Json& bundle) { return bundle.dump_pretty(1) + "\n"; }

// ── the libraries a document uses ──────────────────────────────────────────────────────────────

struct LibrarySet::KindCache {
  std::mutex mutex;
  std::map<std::string, KindArt, std::less<>> kinds;  // only refs that are kinds
};

LibrarySet::LibrarySet() : kind_cache_(std::make_shared<KindCache>()) {}

LibrarySet::LibrarySet(std::vector<ResolvedLibrary> libraries)
    : libraries_(std::move(libraries)), kind_cache_(std::make_shared<KindCache>()) {
  for (const auto& l : libraries_) {
    bool found = false;
    for (auto& [alias, bundle] : by_alias_)
      if (alias == l.use.alias) {
        bundle = l.bundle;
        found = true;
      }
    if (!found) by_alias_.emplace_back(l.use.alias, l.bundle);
  }
  auto is_set = [](const Json* v) {
    return v && v->is_string() && (v->as_string() == "category" || v->as_string() == "arc");
  };
  auto draws = [&](const ResolvedLibrary& l) {
    if (!l.bundle) return false;
    for (const char* section : {"kinds", "shapes"})
      if (const Json* entries = l.bundle->get(section); entries && entries->is_object())
        for (const auto& [_, entry] : entries->as_object())
          if (is_set(entry.get("base")) || is_set(entry.get("outline")) || is_set(entry.get("shape"))) return true;
    return false;
  };
  draws_sets_ = std::ranges::any_of(libraries_, draws);  // stops at the first one
}

std::vector<std::string> LibrarySet::aliases() const {
  std::vector<std::string> out;
  for (const auto& [alias, _] : by_alias_) out.push_back(alias);
  return out;
}

LibraryLookup LibrarySet::lookup() const {
  auto self = std::make_shared<LibrarySet>(*this);
  return [self](std::string_view alias) { return self->library(alias); };
}

KindBaseResolver LibrarySet::kind_bases() const {
  auto self = std::make_shared<LibrarySet>(*this);
  return [self](const std::string& ref) { return self->kind_base(ref); };
}

const Json* LibrarySet::library(std::string_view alias) const {
  for (const auto& [a, bundle] : by_alias_)
    if (a == alias) return bundle.get();
  return nullptr;
}

std::string LibrarySet::dependency_ref(const Json& lib, std::string_view ref) const {
  auto dot = ref.find(':');
  std::string dep_alias(ref.substr(0, dot));
  std::string id(dot == std::string_view::npos ? std::string_view() : ref.substr(dot + 1));
  std::optional<std::string> name;
  for (const auto& [d, _] : members(lib.get("dependencies")))
    if (default_library_alias(d) == dep_alias) {
      name = d;
      break;
    }
  std::string alias = dep_alias;
  if (name)
    for (const auto& l : libraries_) {
      const std::string* n = string_of(l.bundle->get("name"));
      if (n && *n == *name) {
        alias = l.use.alias;
        break;
      }
    }
  return alias + ':' + id;
}

std::optional<Art> LibrarySet::art(std::string_view ref, int depth) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos || dot == 0 || depth > 4) return std::nullopt;
  std::string alias(ref.substr(0, dot));
  std::string id(ref.substr(dot + 1));
  const Json* lib = library(alias);
  if (!lib) return std::nullopt;
  const Json* shapes = lib->get("shapes");
  if (const Json* shape = shapes ? shapes->get(id) : nullptr; truthy(shape)) {
    Art art;
    if (truthy(shape->get("svg"))) {
      const std::string* svg = string_of(shape->get("svg"));
      std::string prefix = drawing_prefix(alias, id);
      art.shape.body = svg ? safe_drawing(*svg, prefix) : safe_drawing(js_string(shape->get("svg")), prefix);
    }
    if (truthy(shape->get("viewBox"))) art.shape.view_box = js_string(shape->get("viewBox"));
    if (truthy(shape->get("base"))) art.shape.base = js_string(shape->get("base"));
    if (truthy(shape->get("width"))) art.shape.width = js_number(shape->get("width"));
    if (truthy(shape->get("height"))) art.shape.height = js_number(shape->get("height"));
    art.kind = kind_ref(*lib, alias, shape->get("kind"));
    const std::string* position = string_of(shape->get("labelPosition"));
    art.shape.label_inside = position && *position == "inside";
    if (const Json* colors = lib->get("colors"); truthy(colors)) {
      for (const auto& c : colors->get("fill") && colors->get("fill")->is_array() ? colors->get("fill")->as_array() : Json::Array{})
        if (std::string color = js_string(&c); plain_color(color)) art.shape.fill_colors.push_back(std::move(color));
      for (const auto& c : colors->get("stroke") && colors->get("stroke")->is_array() ? colors->get("stroke")->as_array() : Json::Array{})
        if (std::string color = js_string(&c); plain_color(color)) art.shape.stroke_colors.push_back(std::move(color));
    }
    const Json* label = shape->get("label");
    art.label = label && !label->is_null() ? js_string(label) : title_case(id);
    return art;
  }
  const Json* composites = lib->get("composites");
  if (const Json* composite = composites ? composites->get(id) : nullptr; truthy(composite)) {
    std::string body;
    const Json* parts = composite->get("parts");
    if (parts && parts->is_array())
      for (const auto& part : parts->as_array()) {
        std::string shape = js_string(part.get("shape"));
        auto inner = art(shape.find(':') != std::string::npos ? dependency_ref(*lib, shape) : alias + ':' + shape, depth + 1);
        if (!inner || !inner->shape.body || inner->shape.body->empty()) continue;
        std::string view_box = inner->shape.view_box
                                   ? *inner->shape.view_box
                                   : "0 0 " + js_number_string(inner->shape.width.value_or(48)) + " " +
                                         js_number_string(inner->shape.height.value_or(48));
        auto attr = [](const std::string& v) { return escape_xml(v); };
        body += "<svg x=\"" + attr(js_string(part.get("x"))) + "\" y=\"" + attr(js_string(part.get("y"))) +
                "\" width=\"" + attr(js_string(part.get("width"))) + "\" height=\"" +
                attr(js_string(part.get("height"))) + "\" viewBox=\"" + attr(view_box) +
                "\" preserveAspectRatio=\"xMidYMid meet\">" + *inner->shape.body + "</svg>";
      }
    Art out;
    out.shape.body = body;
    out.shape.view_box = "0 0 " + js_string(composite->get("width")) + " " + js_string(composite->get("height"));
    out.shape.width = js_number(composite->get("width"));
    out.shape.height = js_number(composite->get("height"));
    out.kind = kind_ref(*lib, alias, composite->get("kind"));
    const Json* label = composite->get("label");
    out.label = label && !label->is_null() ? js_string(label) : title_case(id);
    return out;
  }
  if (const Json* open = lib->get("open"); truthy(open)) {
    Art out;
    const Json* base = open->get("base");
    out.shape.base = base && !base->is_null() ? js_string(base) : "image";
    out.kind = kind_ref(*lib, alias, open->get("kind"));
    out.label = title_case(id);
    return out;
  }
  return std::nullopt;
}

namespace {

/// A manifest's `factStyles`: fact → the style keys it adds when it holds.
std::vector<std::pair<std::string, Style>> fact_styles(const Json* entry) {
  std::vector<std::pair<std::string, Style>> out;
  for (const auto& [fact, look] : members(entry)) {
    Style style;
    for (const auto& [key, v] : members(&look))
      if (const std::string* value = string_of(&v)) style.set(key, *value);
    out.emplace_back(fact, std::move(style));
  }
  return out;
}

}  // namespace

// What the manifest entry says, built once per kind and notation: the renderer, layout and
// analysis call it per element. Facts are kind_facts(), computed where they are read.
std::optional<KindArt> LibrarySet::kind(std::string_view ref, std::string_view notation) const {
  if (!kind_cache_) return kind_entry(ref, notation);  // a moved-from set
  // Kept by the kind and the notation it is drawn in (none, or `alias:name`).
  std::string key(ref);
  if (!notation.empty()) {
    key += '\n';
    key += notation;
  }
  {
    std::lock_guard lock(kind_cache_->mutex);
    if (auto it = kind_cache_->kinds.find(key); it != kind_cache_->kinds.end()) return it->second;
  }
  // Built outside the lock, as safe_drawing does; a kind built twice at once is the same kind.
  std::optional<KindArt> built = kind_entry(ref, notation);
  // A ref that is no kind is not kept: a long-lived set sees every kind typed on the way.
  if (!built) return built;
  std::lock_guard lock(kind_cache_->mutex);
  return kind_cache_->kinds.emplace(std::move(key), std::move(*built)).first->second;
}

bool LibrarySet::has_kind(std::string_view ref) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos || dot == 0) return false;
  const Json* lib = library(ref.substr(0, dot));
  if (!lib) return false;
  const std::string id(ref.substr(dot + 1));
  const Json* kinds = lib->get("kinds");
  if (const Json* k = kinds ? kinds->get(id) : nullptr; truthy(k) && k->is_object()) return true;
  const Json* shapes = lib->get("shapes");
  const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
  return shape && shape->is_object() && truthy(shape->get("kind"));
}

std::optional<std::string> LibrarySet::kind_base(std::string_view ref) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos || dot == 0) return std::nullopt;
  std::string alias(ref.substr(0, dot));
  const Json* lib = library(alias);
  if (!lib) return std::nullopt;
  const std::string id(ref.substr(dot + 1));
  const Json* kinds = lib->get("kinds");
  if (const Json* k = kinds ? kinds->get(id) : nullptr; truthy(k) && k->is_object()) {
    auto base = kind_ref(*lib, alias, k->get("kind"));
    if (base && *base == ref) return std::nullopt;  // built on itself, as kind_entry reads it
    return base;
  }
  const Json* shapes = lib->get("shapes");
  const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
  if (!shape || !shape->is_object() || !truthy(shape->get("kind"))) return std::nullopt;
  return kind_ref(*lib, alias, shape->get("kind"));
}

std::vector<FactSpec> LibrarySet::kind_facts(std::string_view ref) const {
  auto lookup = [this](std::string_view alias) { return library(alias); };
  auto bases = [this](const std::string& r) { return kind_base(r); };
  return element_fact_specs({}, ref, lookup, bases);
}

std::optional<KindArt> LibrarySet::kind_entry(std::string_view ref, std::string_view notation) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos || dot == 0) return std::nullopt;
  std::string alias(ref.substr(0, dot));
  std::string id(ref.substr(dot + 1));
  const Json* lib = library(alias);
  const Json* kinds = lib ? lib->get("kinds") : nullptr;
  const Json* k = kinds ? kinds->get(id) : nullptr;
  // The notation's drawings, laid over this kind and over the kinds it is built on.
  const Json* drawing = notation.empty() ? nullptr : notation_entry(lib, alias, notation);
  // Stable addresses for the kinds a drawing is laid over; made only with a notation, as this
  // runs for every element on every layout.
  std::optional<std::deque<Json>> drawn_kinds;
  auto drawn = [&](const Json* entry, std::string_view kind_id) -> const Json* {
    if (!drawing || !entry || !entry->is_object()) return entry;
    auto over = drawn_by(*entry, drawing, "kinds", kind_id);
    if (!over) return entry;
    if (!drawn_kinds) drawn_kinds.emplace();
    return &drawn_kinds->emplace_back(std::move(*over));
  };
  const Json* const own_entry = k;  // the manifest's own, for telling a cycle
  k = drawn(k, id);
  if (!truthy(k) || !k->is_object()) {
    // A shape that says which kind of element it draws is a kind too: `team.store "Orders"`
    // draws the shape, as `database "Orders" shape team.store` does.
    const Json* shapes = lib ? lib->get("shapes") : nullptr;
    const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
    if (!shape || !shape->is_object() || !truthy(shape->get("kind"))) return std::nullopt;
    KindArt out;
    out.shape = std::string(ref);
    out.base = kind_ref(*lib, alias, shape->get("kind"));
    out.notation = js_string(lib->get("name"));
    out.notation += ':';
    out.notation += id;
    // Its outline is that of the kind it draws: a user task's is a task's.
    // kind_ref qualified it, so it is this library's own: read its `base` without building a
    // second KindArt (this runs for every BPMN element on every re-layout).
    if (out.base && out.base->find(':') != std::string::npos && kinds)
      if (const std::string* drawn_id = string_of(shape->get("kind")))
        if (const Json* drawn_kind = kinds->get(*drawn_id))
          if (const std::string* b = string_of(drawn_kind->get("base")); b && !b->empty()) out.outline = *b;
    if (!out.outline && out.base) out.outline = kind_shape(*out.base);  // a built-in kind's
    // And its compartments, as lowering reads them (manifest_kind_compartments): the drawn kind's
    // whole KindArt only when it has any, which most shapes' kinds do not.
    if (out.base && out.base->find(':') != std::string::npos)
      if (const std::string* drawn_id = string_of(shape->get("kind")))
        if (auto names = manifest_kind_compartments(*lib, *drawn_id); names && !names->empty())
          if (auto drawn_art = this->kind(*out.base)) out.compartments = std::move(drawn_art->compartments);
    const std::string* label = string_of(shape->get("label"));
    out.label = label && !label->empty() ? *label : title_case(id);
    return out;
  }
  auto text = [&](const char* key) -> std::optional<std::string> {
    const std::string* v = string_of(k->get(key));
    return v && !v->empty() ? std::optional<std::string>(*v) : std::nullopt;
  };
  KindArt out;
  // `base` is the outline either way: what a shape-less kind draws, and what layout and the
  // exporters use for a kind drawn by a library shape.
  out.outline = text("base");
  const std::optional<std::string> own_shape = text("shape");
  // A shape of this library, or a dependency's (`dep:shape`).
  auto qualify_shape = [&](const std::string& shape) {
    return shape.find(':') == std::string::npos ? alias + ':' + shape : dependency_ref(*lib, shape);
  };
  if (own_shape)
    out.shape = qualify_shape(*own_shape);
  else
    out.shape = out.outline;
  out.fill = text("fill");
  out.stroke = text("stroke");
  out.text = text("fontColor");
  out.stereotype = text("stereotype");
  out.label = text("label").value_or(title_case(id));
  auto size = [](const Json& of, const char* key) -> std::optional<double> {
    const Json* v = of.get(key);
    return v && v->is_number() && v->as_number() > 0 ? std::optional<double>(v->as_number()) : std::nullopt;
  };
  out.width = size(*k, "width");
  out.height = size(*k, "height");
  const Json* hide = k->get("hideName");
  out.hide_name = hide && hide->is_bool() && hide->as_bool();
  const Json* kind_label = k->get("kindLabel");
  out.kind_label = kind_label && kind_label->is_bool() && kind_label->as_bool();
  const Json* closed = k->get("closed");
  out.closed = closed && closed->is_bool() && closed->as_bool();
  const Json* attached = k->get("attached");
  out.attached = attached && attached->is_bool() && attached->as_bool();
  const Json* hidden = k->get("hidden");
  out.hidden = hidden && hidden->is_bool() && hidden->as_bool();
  out.key_area = text("keyArea");
  // The compartments a manifest kind declares, in order.
  auto compartments_of = [](const Json& of) {
    std::vector<KindCompartment> list;
    if (const Json* entries = of.get("compartments"); entries && entries->is_array())
      for (const Json& entry : entries->as_array()) {
        const std::string* name = compartment_entry_name(entry);
        if (!name || !is_compartment_name(*name)) continue;
        KindCompartment c;
        c.name = *name;
        if (entry.is_object()) {
          if (const std::string* title = string_of(entry.get("title")); title && !title->empty()) c.title = *title;
          const Json* keep = entry.get("keepEmpty");
          c.keep_empty = keep && keep->is_bool() && keep->as_bool();
          const std::string* placement = string_of(entry.get("placement"));
          c.corner = placement && *placement == "corner";
        }
        list.push_back(std::move(c));
      }
    return list;
  };
  out.compartments = compartments_of(*k);
  for (const auto& [key, v] : members(k->get("style")))
    if (const std::string* value = string_of(&v)) out.style.set(key, *value);
  for (const auto& [fact, m] : members(k->get("marks"))) {
    const std::string* mark_text = string_of(m.get("text"));
    out.marks.push_back({fact, mark_text ? *mark_text : std::string()});
  }
  out.fact_styles = fact_styles(k->get("factStyles"));
  out.notation = js_string(lib->get("name"));
  out.notation += ':';
  out.notation += id;
  // The kind it is built on (`process` for `fc:merge`, `fc:data` for `fc:tape`), so that a style
  // block or a selector for that kind reaches it; a kind without an outline of its own draws that
  // kind's.
  if (const std::string* built_on = string_of(k->get("kind")); built_on && *built_on != id)
    out.base = kind_ref(*lib, alias, k->get("kind"));
  if (!out.outline && out.base) {
    // The nearest look up the kinds it is built on: the first of this library's own (which win,
    // as in kind_ref) with a `shape` or a `base`, else a built-in kind's outline. At most as many
    // steps as the library has kinds, so a cycle ends.
    std::optional<std::string> inherited_shape;
    const Json* at = k;
    for (std::size_t steps = kinds->as_object().size(); steps > 0; --steps) {
      const std::string* up = string_of(at->get("kind"));
      if (!up || up->empty()) break;
      const Json* parent = drawn(kinds->get(*up), *up);
      if (!parent || !parent->is_object()) {
        out.outline = kind_shape(*up);
        break;
      }
      const std::string* outline = string_of(parent->get("base"));
      const std::string* shape = string_of(parent->get("shape"));
      if (outline && !outline->empty()) out.outline = *outline;
      // The nearest shape wins, but the outline (layout, hit-testing, exports) still comes from
      // further up.
      if (!inherited_shape && shape && !shape->empty()) inherited_shape = qualify_shape(*shape);
      if (out.outline) break;
      at = parent;
    }
    if (!own_shape) out.shape = inherited_shape ? inherited_shape : out.outline;
  }
  if (out.base) {
    // What else it takes from this library's kinds it is built on, as a document's kind does from
    // its base: the nearest size (width and height together) and hideName, and their compartments
    // before its own (one it repeats keeps the base's place, which validate_manifest warns about).
    // Bounded by the number of kinds, so a cycle ends.
    bool hide_set = hide && hide->is_bool();
    bool kind_label_set = kind_label && kind_label->is_bool();
    const Json* at = own_entry;  // the manifest's own entries, compared to stop at a cycle
    for (std::size_t steps = kinds->as_object().size(); steps > 0; --steps) {
      const std::string* up = string_of(at->get("kind"));
      if (!up || up->empty()) break;
      const Json* own_parent = kinds->get(*up);
      // A kind built on its own name, which validate_manifest rejects, or a cycle: stop.
      if (!own_parent || !own_parent->is_object() || own_parent == own_entry || own_parent == at) break;
      const Json* parent = drawn(own_parent, *up);
      if (!out.width && !out.height) {  // a size goes as a pair
        out.width = size(*parent, "width");
        out.height = size(*parent, "height");
      }
      if (const Json* h = parent->get("hideName"); !hide_set && h && h->is_bool()) {
        out.hide_name = h->as_bool();
        hide_set = true;
      }
      if (const Json* l = parent->get("kindLabel"); !kind_label_set && l && l->is_bool()) {
        out.kind_label = l->as_bool();
        kind_label_set = true;
      }
      std::vector<KindCompartment> theirs = compartments_of(*parent);
      std::erase_if(out.compartments, [&](const KindCompartment& o) {
        return std::ranges::any_of(theirs, [&](const KindCompartment& c) { return o.name == c.name; });
      });
      out.compartments.insert(out.compartments.begin(), std::make_move_iterator(theirs.begin()),
                              std::make_move_iterator(theirs.end()));
      at = own_parent;
    }
  }
  const Json* abstract = k->get("abstract");
  out.abstract = abstract && abstract->is_bool() && abstract->as_bool();
  const Json* on = k->get("on");
  out.sits_on = on && on->is_bool() && on->as_bool();
  if (const Json* own = k->get("drawing"); own && own->is_object())
    out.drawing = std::make_shared<const KindDrawing>(kind_drawing(*lib, alias, kinds, id, *own));
  return out;
}

KindDrawing LibrarySet::kind_drawing(const Json& lib, const std::string& alias, const Json* kinds, const std::string& id,
                                     const Json& drawing) {
  KindDrawing out;
  auto number = [&](const Json* v, double fallback) { return v && v->is_number() ? v->as_number() : fallback; };
  out.width = number(drawing.get("width"), 48);
  out.height = number(drawing.get("height"), 48);
  const std::string* position = string_of(drawing.get("labelPosition"));
  out.label_inside = position && *position == "inside";
  if (const Json* row = drawing.get("row"); row && row->is_object()) {
    out.row_x = number(row->get("x"), out.width / 2);
    out.row_y = number(row->get("y"), out.height / 2);
    out.row_step = number(row->get("step"), 16);
  }
  const Json* parts = lib.get("parts");
  auto body_of = [&](const std::string& part, const Json* entry) -> std::optional<std::string> {
    const std::string* svg = entry ? string_of(entry->get("svg")) : nullptr;
    if (!svg) return std::nullopt;
    return safe_drawing(*svg, drawing_prefix(alias, "part_" + part));
  };
  const Json* layers = drawing.get("layers");
  if (!layers || !layers->is_array()) return out;
  for (const Json& l : layers->as_array()) {
    const std::string* name = string_of(l.get("part"));
    if (!name) continue;
    DrawingLayer layer;
    const auto open = name->find('{');
    const auto close = open == std::string::npos ? std::string::npos : name->find('}', open);
    if (close == std::string::npos) {
      if (auto body = body_of(*name, parts ? parts->get(*name) : nullptr)) layer.bodies.emplace_back("", std::move(*body));
    } else {
      // One body per value: the parts whose names fill the `{fact}` with a word.
      layer.fact = name->substr(open + 1, close - open - 1);
      const std::string_view prefix = std::string_view(*name).substr(0, open);
      const std::string_view suffix = std::string_view(*name).substr(close + 1);
      for (const auto& [part, entry] : members(parts)) {
        if (part.size() <= prefix.size() + suffix.size() || !part.starts_with(prefix) || !part.ends_with(suffix))
          continue;
        std::string value = part.substr(prefix.size(), part.size() - prefix.size() - suffix.size());
        if (value.find('_') != std::string::npos) continue;  // `marker_timer_filled` is no `marker_{trigger}`
        if (auto body = body_of(part, &entry)) layer.bodies.emplace_back(std::move(value), std::move(*body));
      }
    }
    for (const auto& [fact, values] : members(l.get("if"))) {
      std::vector<std::string> allowed;
      if (values.is_array()) {
        for (const auto& v : values.as_array())
          if (const std::string* word = string_of(&v)) allowed.push_back(*word);
      } else if (const std::string* word = string_of(&values)) {
        allowed.push_back(*word);
      }
      layer.when.emplace_back(fact, std::move(allowed));
    }
    for (const auto& [key, value] : members(l.get("unlessStyle")))
      if (const std::string* v = string_of(&value)) layer.unless_style.emplace_back(key, *v);
    const Json* row = l.get("row");
    layer.row = row && row->is_bool() && row->as_bool();
    out.layers.push_back(std::move(layer));
  }
  // The defaults of the facts it declares, then of those of the kinds it is built on: the
  // nearest declaration of a fact wins.
  std::set<std::string, std::less<>> seen_kinds;
  std::string at = id;
  while (kinds && !at.empty() && seen_kinds.insert(at).second) {
    const Json* k = kinds->get(at);
    if (!k || !k->is_object()) break;
    for (const auto& [fact, spec] : members(k->get("facts"))) {
      if (std::ranges::any_of(out.defaults, [&](const auto& d) { return d.first == fact; })) continue;
      const Json* d = spec.get("default");
      if (d && d->is_bool()) out.defaults.emplace_back(fact, d->as_bool() ? "true" : "false");
      else if (const std::string* word = string_of(d)) out.defaults.emplace_back(fact, *word);
    }
    const std::string* base = string_of(k->get("kind"));
    at = base ? *base : std::string();
  }
  return out;
}

std::optional<std::string> LibrarySet::kind_ref(const Json& lib, const std::string& alias, const Json* kind) const {
  if (!truthy(kind)) return std::nullopt;
  std::string id = js_string(kind);
  const Json* kinds = lib.get("kinds");
  // A library's own kind wins over a built-in kind of the same name.
  if (truthy(kinds ? kinds->get(id) : nullptr)) return alias + ':' + id;
  return id;
}

std::optional<std::string> LibrarySet::renamed(std::string_view ref, bool relationship, bool kind_only) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos) return std::nullopt;
  const Json* lib = library(ref.substr(0, dot));
  if (!lib) return std::nullopt;
  return renamed_spelling(*lib, relationship, ref.substr(dot + 1), ref.substr(0, dot), kind_only);
}

std::vector<std::string> LibrarySet::kinds_built_on(std::string_view ref) const {
  std::vector<std::string> out;
  auto dot = ref.find(':');
  if (dot == std::string_view::npos) return out;
  const std::string alias(ref.substr(0, dot));
  const Json* lib = library(alias);
  const Json* kinds = lib ? lib->get("kinds") : nullptr;
  for (const auto& [id, k] : members(kinds)) {
    const Json* abstract = k.get("abstract");
    if (abstract && abstract->is_bool() && abstract->as_bool()) continue;
    // Built on it directly or through other kinds of the library.
    std::set<std::string, std::less<>> seen;
    for (const std::string* base = string_of(k.get("kind")); base && seen.insert(*base).second;) {
      if (alias + ':' + *base == ref) {
        out.push_back(alias + ':' + id);
        break;
      }
      const Json* next = kinds->get(*base);
      base = next ? string_of(next->get("kind")) : nullptr;
    }
  }
  return out;
}

ShapeResolver LibrarySet::resolver() const {
  auto self = std::make_shared<LibrarySet>(*this);
  return [self](const std::string& ref) -> std::optional<ShapeArt> {
    auto a = self->art(ref);
    return a ? std::optional<ShapeArt>(a->shape) : std::nullopt;
  };
}

namespace {
/// The first error the manifest check finds in the theme `id` of a library, if any.
std::optional<std::string> theme_error(const Json& lib, std::string_view id) {
  const std::string prefix = "themes." + std::string(id);
  for (const auto& issue : validate_manifest(lib))
    if (issue.error && issue.path && (*issue.path == prefix || issue.path->starts_with(prefix + ".")))
      return issue.message;
  return std::nullopt;
}

/// A library's theme entry, when it has one by that name.
const Json* theme_entry(const Json* lib, std::string_view id) {
  const Json* themes = lib ? lib->get("themes") : nullptr;
  const Json* entry = themes && themes->is_object() ? themes->get(id) : nullptr;
  return entry && entry->is_object() ? entry : nullptr;
}
}  // namespace

std::optional<std::string> LibrarySet::theme_problem(std::string_view ref) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos) return std::nullopt;
  const Json* lib = library(ref.substr(0, dot));
  if (!lib) return std::nullopt;  // the `use` is what is reported
  if (!theme_entry(lib, ref.substr(dot + 1))) return "No theme \"" + std::string(ref) + "\" in its library";
  if (theme(ref)) return std::nullopt;
  auto error = theme_error(*lib, ref.substr(dot + 1));
  return "The library's theme \"" + std::string(ref) + "\" cannot be read" +
         (error ? ": " + *error + " (the library needs an update)" : "");
}

std::optional<ThemeDef> LibrarySet::theme(std::string_view ref) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos) return std::nullopt;
  std::string alias(ref.substr(0, dot));
  std::string id(ref.substr(dot + 1));
  const Json* lib = library(alias);
  const Json* entry = theme_entry(lib, id);
  if (!entry) return std::nullopt;
  // The old spelling (`nodes`, `edge`, `edgeText`) is not read: such a theme is not drawn half.
  for (const char* old : {"nodes", "edge", "edgeText"})
    if (entry->get(old)) return std::nullopt;
  const Json* themes = lib->get("themes");
  Json named = *entry;
  named.set("name", std::string(ref));
  auto def = theme_from_json(named);
  if (!def) return std::nullopt;
  // A rule names a built-in kind, the library's own kind or line (`task`, which the document reads
  // as `alias:task`), or `dep:kind` of a dependency.
  // A library's own kind is one of its `kinds` or a shape that names the kind it draws.
  const Json* own_lines = lib->get("relationships");
  for (auto& rule : def->rules) {
    if (!rule.kind) continue;
    if (rule.kind->find(':') != std::string::npos) {
      rule.kind = dependency_ref(*lib, *rule.kind);
      continue;
    }
    std::string own_ref = alias + ':' + *rule.kind;
    bool own = rule.target == StyleTarget::Relationships ? own_lines && own_lines->is_object() && own_lines->get(*rule.kind)
                                                          : has_kind(own_ref);
    if (own) rule.kind = std::move(own_ref);
  }
  // `extends` names another theme of this library, a built-in, or `dep:theme` of a dependency.
  // The library's own theme wins over a built-in of the same name, so a library written before
  // that built-in existed keeps its meaning; a theme extending its own name means the built-in.
  if (def->base) {
    if (def->base->find(':') != std::string::npos)
      def->base = dependency_ref(*lib, *def->base);
    else if (*def->base != id && themes->get(*def->base))
      def->base = alias + ':' + *def->base;
  }
  return std::move(*def);
}

std::vector<std::string> LibrarySet::theme_refs() const {
  std::vector<std::string> out;
  for (const auto& [alias, bundle] : by_alias_)
    for (const auto& [id, _] : members(bundle->get("themes"))) out.push_back(alias + ':' + id);
  return out;
}

std::optional<std::string> LibrarySet::two_way(std::string_view ref) const {
  const Json* entry = relationship_entry(ref);
  const std::string* spelled = entry ? string_of(entry->get("twoWay")) : nullptr;
  return spelled ? std::optional<std::string>(*spelled) : std::nullopt;
}

const Json* LibrarySet::relationship_entry(std::string_view ref) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos || dot == 0) return nullptr;
  const Json* lib = library(ref.substr(0, dot));
  const Json* kinds = lib ? lib->get("relationships") : nullptr;
  const Json* entry = kinds && kinds->is_object() ? kinds->get(ref.substr(dot + 1)) : nullptr;
  return entry && entry->is_object() ? entry : nullptr;
}

const Json* LibrarySet::relationship_entry(std::string_view ref, std::string_view notation,
                                          std::optional<Json>& drawn) const {
  const Json* entry = relationship_entry(ref);
  if (!entry || notation.empty()) return entry;
  auto dot = ref.find(':');
  const Json* n = notation_entry(library(ref.substr(0, dot)), ref.substr(0, dot), notation);
  return (drawn = drawn_by(*entry, n, "relationships", ref.substr(dot + 1))) ? &*drawn : entry;
}

std::optional<Style> LibrarySet::relationship_kind(std::string_view ref, std::string_view notation) const {
  std::optional<Json> drawn;
  const Json* entry = relationship_entry(ref, notation, drawn);
  if (!entry) return std::nullopt;
  Style out;
  for (const auto& [k, v] : members(entry->get("style")))
    if (const std::string* value = string_of(&v)) out.set(k, *value);
  return out;
}

std::optional<std::pair<RelationshipEnd, RelationshipEnd>> LibrarySet::relationship_ends(std::string_view ref) const {
  const Json* entry = relationship_entry(ref);
  return entry ? relationship_ends_of(*entry) : std::nullopt;
}

std::optional<LineNotation> LibrarySet::line_notation(std::string_view ref, std::string_view notation) const {
  std::optional<Json> drawn;
  const Json* entry = relationship_entry(ref, notation, drawn);
  if (!entry) return std::nullopt;
  LineNotation out;
  // `{ "arrow", "fill", "text" }` for each multiplicity.
  auto read_arrows = [](const Json* arrows, StringMap& names, StringMap& texts, std::vector<std::string>& hollow) {
    for (const auto& [multiplicity, arrow] : members(arrows)) {
      if (!arrow.is_object()) continue;
      if (const std::string* a = string_of(arrow.get("arrow")); a && !a->empty()) names.set(multiplicity, *a);
      if (const Json* t = arrow.get("text"); t && t->is_string()) texts.set(multiplicity, t->as_string());
      if (const Json* f = arrow.get("fill"); f && f->is_bool() && !f->as_bool()) hollow.push_back(multiplicity);
    }
  };
  read_arrows(entry->get("endArrows"), out.end_arrows, out.end_texts, out.hollow_ends);
  read_arrows(entry->get("sourceArrows"), out.source_arrows, out.source_texts, out.hollow_sources);
  out.fact_styles = fact_styles(entry->get("factStyles"));
  if (const std::string* end = string_of(entry->get("participationEnd")))
    out.participation_end = *end == "source" ? LineEnd::Source : *end == "target" ? LineEnd::Target : LineEnd::None;
  auto flag = [&](const Json& of, const char* key) {
    const Json* v = of.get(key);
    return v && v->is_bool() && v->as_bool();
  };
  out.participation = flag(*entry, "participation");
  out.nest = flag(*entry, "nest");
  for (const auto& [fact, target] : members(entry->get("targetFacts")))
    if (const std::string* t = string_of(&target); t && !t->empty()) out.target_facts.emplace_back(fact, *t);
  // The node names a kind of the same library: `alias:kind`, drawn as the notation draws it.
  if (const std::string* node = string_of(entry->get("node")); node && !node->empty())
    out.node = std::string(ref.substr(0, ref.find(':') + 1)) + *node;
  if (out == LineNotation{}) return std::nullopt;
  return out;
}

std::vector<std::pair<std::string, std::string>> LibrarySet::end_multiplicities(std::string_view ref) const {
  // What the usual multiplicities say, for a picker to show beside them.
  static constexpr std::pair<std::string_view, std::string_view> kSays[] = {
      {"1", "exactly one"}, {"0..1", "zero or one"}, {"1..*", "one or more"}, {"0..*", "zero or more"},
      {"*", "many"},        {"N", "many"},           {"M", "many"}};
  std::vector<std::pair<std::string, std::string>> out;
  const Json* entry = relationship_entry(ref);
  for (const auto& [multiplicity, arrow] : members(entry ? entry->get("endArrows") : nullptr)) {
    // `{ "arrow": "ERoneToMany" }`: only the multiplicities the kind draws as an arrowhead of its own.
    const std::string* drawn = arrow.is_object() ? string_of(arrow.get("arrow")) : nullptr;
    if (!drawn || drawn->empty()) continue;
    std::string shown = multiplicity;
    if (auto says = std::ranges::find(kSays, multiplicity, &std::pair<std::string_view, std::string_view>::first);
        says != std::end(kSays))
      shown += "  " + std::string(says->second);
    out.emplace_back(multiplicity, std::move(shown));
  }
  return out;
}

std::vector<LineConnection> LibrarySet::line_connections() const {
  std::vector<LineConnection> out;
  for (const auto& [alias, bundle] : by_alias_)
    for (const auto& [id, entry] : members(bundle->get("relationships"))) {
      const Json* connects = entry.get("connects");
      if (!connects || !connects->is_array()) continue;
      for (const auto& pair : connects->as_array()) {
        LineConnection c{alias + ':' + id, {}, {}};
        auto read = [&](const char* side, std::vector<std::string>& into) {
          const Json* list = pair.is_object() ? pair.get(side) : nullptr;
          if (!list || !list->is_array()) return;
          for (const auto& kind : list->as_array())
            if (kind.is_string()) into.push_back(alias + ':' + kind.as_string());
        };
        read("source", c.source);
        read("target", c.target);
        if (!c.source.empty() || !c.target.empty()) out.push_back(std::move(c));
      }
    }
  return out;
}

std::vector<std::pair<std::string, std::string>> LibrarySet::relationship_kinds() const {
  std::vector<std::pair<std::string, std::string>> out;
  for (const auto& [alias, bundle] : by_alias_)
    for (const auto& [id, entry] : members(bundle->get("relationships"))) {
      const std::string* label = string_of(entry.get("label"));
      out.emplace_back(alias + ':' + id, label && !label->empty() ? *label : title_case(id));
    }
  return out;
}

RelationshipKindResolver LibrarySet::relationship_kind_resolver() const {
  auto self = std::make_shared<LibrarySet>(*this);
  return [self](const std::string& ref) { return self->relationship_kind(ref); };
}

ThemeResolver LibrarySet::theme_resolver() const {
  auto self = std::make_shared<LibrarySet>(*this);
  return [self](const std::string& ref) { return self->theme(ref); };
}

std::optional<NotationInfo> LibrarySet::notation(std::string_view ref) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos) return std::nullopt;
  const Json* entry = notation_entry(library(ref.substr(0, dot)), ref.substr(0, dot), ref);
  if (!entry) return std::nullopt;
  NotationInfo out;
  out.ref = std::string(ref);
  const std::string* label = string_of(entry->get("label"));
  out.label = label && !label->empty() ? *label : title_case(std::string(ref.substr(dot + 1)));
  if (const std::string* d = string_of(entry->get("description")); d && !d->empty()) out.description = *d;
  return out;
}

std::vector<NotationInfo> LibrarySet::notations() const {
  std::vector<NotationInfo> out;
  for (const auto& [alias, bundle] : by_alias_)
    for (const auto& [id, _] : members(bundle->get("notations")))
      if (auto n = notation(alias + ':' + id)) out.push_back(std::move(*n));
  return out;
}

std::optional<std::string> LibrarySet::notation_problem(std::string_view ref) const {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos || !library(ref.substr(0, dot))) return std::nullopt;  // the `use` is reported
  if (notation(ref)) return std::nullopt;
  std::string known;
  for (const auto& [id, _] : members(library(ref.substr(0, dot))->get("notations")))
    known += (known.empty() ? "" : ", ") + std::string(ref.substr(0, dot)) + ':' + id;
  return "No notation \"" + std::string(ref) + "\" in its library" +
         (known.empty() ? std::string(" (it has none)") : " (notations: " + known + ")");
}

LibraryArt LibrarySet::renderer() const {
  // One copy of the set, shared by the resolvers.
  auto self = std::make_shared<const LibrarySet>(*this);
  LibraryArt out{[self](const std::string& ref) -> std::optional<ShapeArt> {
                   auto a = self->art(ref);
                   return a ? std::optional<ShapeArt>(a->shape) : std::nullopt;
                 },
                 [self](const std::string& ref) { return self->kind(ref); },
                 [self](const std::string& ref) { return self->theme(ref); },
                 [self](const std::string& ref) { return self->relationship_kind(ref); },
                 [self](const std::string& ref) { return self->relationship_ends(ref); },
                 [self](const std::string& ref) { return self->line_notation(ref); }};
  out.kind_facts = [self](const std::string& ref) { return self->kind_facts(ref); };
  // A notation's drawings are merged from JSON, so each is worked out once per kind and kept: the
  // measure and the renderer ask for every element's kind on every layout.
  struct Drawn {
    std::mutex mutex;
    std::unordered_map<std::string, std::optional<KindArt>> kinds;
    std::unordered_map<std::string, std::optional<Style>> relationships;
    std::unordered_map<std::string, std::optional<LineNotation>> line_notations;
  };
  struct Notations {
    std::mutex mutex;
    std::unordered_map<std::string, std::optional<NotationArt>> arts;
  };
  auto notations = std::make_shared<Notations>();
  out.notations = [self, notations](const std::string& notation) -> std::optional<NotationArt> {
    std::lock_guard lock(notations->mutex);
    if (auto it = notations->arts.find(notation); it != notations->arts.end()) return it->second;
    // Only notations the libraries have are kept: a view may name any.
    auto dot = notation.find(':');
    const std::string_view alias = std::string_view(notation).substr(0, dot == std::string::npos ? 0 : dot);
    const Json* lib = dot == std::string::npos ? nullptr : self->library(alias);
    const Json* entry = notation_entry(lib, alias, notation);
    if (!entry) return std::nullopt;
    auto drawn = std::make_shared<Drawn>();
    auto it = notations->arts.try_emplace(notation).first;
    it->second = NotationArt{
        [self, notation, drawn](const std::string& ref) {
          std::lock_guard kinds_lock(drawn->mutex);
          auto [at, added] = drawn->kinds.try_emplace(ref);
          if (added) at->second = self->kind(ref, notation);
          return at->second;
        },
        [self, notation, drawn](const std::string& ref) {
          std::lock_guard lines_lock(drawn->mutex);
          auto [at, added] = drawn->relationships.try_emplace(ref);
          if (added) at->second = self->relationship_kind(ref, notation);
          return at->second;
        },
        [self, notation, drawn](const std::string& ref) {
          std::lock_guard lines_lock(drawn->mutex);
          auto [at, added] = drawn->line_notations.try_emplace(ref);
          if (added) at->second = self->line_notation(ref, notation);
          return at->second;
        }};
    it->second->redraws = redraws(*lib, *entry);
    return it->second;
  };
  out.line_connections = self->line_connections();
  return out;
}

std::vector<PaletteItem> LibrarySet::kind_items(const std::vector<PaletteItem>& palette) {
  std::set<std::string, std::less<>> kinds;
  for (const auto& p : palette)
    if (p.type == "kind") kinds.insert(p.ref);
  std::vector<PaletteItem> out;
  for (const auto& p : palette)
    if (p.type == "kind" || (p.type == "shape" && p.kind && !kinds.count(p.ref))) out.push_back(p);
  return out;
}

std::vector<PaletteItem> LibrarySet::palette() const {
  std::vector<PaletteItem> items;
  auto strings = [](const Json* v) {
    std::vector<std::string> out;
    if (v && v->is_array())
      for (const auto& x : v->as_array()) out.push_back(js_string(&x));
    return out;
  };
  for (const auto& [use, bundle] : libraries_) {
    std::string library_name = js_string(bundle->get("name"));
    auto label_of = [](const Json& e, const std::string& id) {
      const Json* l = e.get("label");
      return l && !l->is_null() ? js_string(l) : title_case(id);
    };
    auto category_of = [&](const Json& e, const std::string& fallback) {
      const Json* c = e.get("category");
      return c && !c->is_null() ? js_string(c) : fallback;
    };
    for (const char* type : {"shape", "composite"}) {
      for (const auto& [id, s] : members(bundle->get(std::string(type) == "shape" ? "shapes" : "composites"))) {
        PaletteItem item;
        item.type = type;
        item.alias = use.alias;
        item.library = library_name;
        item.id = id;
        item.ref = use.alias + ':' + id;
        item.label = label_of(s, id);
        item.category = category_of(s, library_name);
        item.kind = kind_ref(*bundle, use.alias, s.get("kind"));
        item.keywords = strings(s.get("keywords"));
        item.art = art(item.ref);
        items.push_back(std::move(item));
      }
    }
    for (const auto& [id, k] : members(bundle->get("kinds"))) {
      auto kind = this->kind(use.alias + ':' + id);
      if (!kind || kind->abstract) continue;  // no element is of a kind only built on
      PaletteItem item;
      item.type = "kind";
      item.alias = use.alias;
      item.library = library_name;
      item.id = id;
      item.ref = use.alias + ':' + id;
      item.label = kind->label;
      item.category = category_of(k, "Kinds");
      item.kind = item.ref;
      item.keywords = strings(k.get("keywords"));
      if (kind->drawing) {
        // Drawn as an element that states no facts.
        Art drawn;
        drawn.shape = draw_kind(*kind->drawing, {}, Style{});
        drawn.kind = item.ref;
        drawn.label = kind->label;
        item.art = std::move(drawn);
      } else if (kind->shape) {
        item.art = art(*kind->shape);
        if (!item.art) {
          // A base shape: the palette draws its outline.
          Art base;
          base.shape.base = kind->shape;
          base.kind = item.ref;
          base.label = kind->label;
          item.art = std::move(base);
        }
      }
      if (truthy(k.get("description"))) item.description = js_string(k.get("description"));
      items.push_back(std::move(item));
    }
    for (const auto& [id, f] : members(bundle->get("fragments"))) {
      PaletteItem item;
      item.type = "fragment";
      item.alias = use.alias;
      item.library = library_name;
      item.id = id;
      item.ref = use.alias + ':' + id;
      item.label = label_of(f, id);
      item.category = category_of(f, "Fragments");
      if (truthy(f.get("description"))) item.description = js_string(f.get("description"));
      items.push_back(std::move(item));
    }
  }
  return items;
}

const Json* LibrarySet::fragment(std::string_view alias, std::string_view id) const {
  const Json* lib = library(alias);
  const Json* fragments = lib ? lib->get("fragments") : nullptr;
  return fragments ? fragments->get(id) : nullptr;
}

std::optional<std::string> LibrarySet::expand(std::string_view alias, std::string_view id,
                                              const std::map<std::string, std::string, std::less<>>& values) const {
  const Json* f = fragment(alias, id);
  if (!f || !truthy(f)) return std::nullopt;
  return expand_fragment(*f, values, std::string(alias));
}

std::vector<std::pair<std::string, std::string>> LibrarySet::mapping(std::string_view format) const {
  std::vector<std::pair<std::string, std::string>> out;
  for (const auto& [use, bundle] : libraries_) {
    const Json* mappings = bundle->get("mappings");
    for (const auto& [foreign, id] : members(mappings ? mappings->get(format) : nullptr)) {
      bool seen = std::any_of(out.begin(), out.end(), [&](const auto& p) { return p.first == foreign; });
      if (!seen) out.emplace_back(foreign, use.alias + ':' + js_string(&id));
    }
  }
  return out;
}

Json to_json(const PaletteItem& item) {
  Json o(Json::Object{{"type", Json(item.type)},
                      {"alias", Json(item.alias)},
                      {"library", Json(item.library)},
                      {"id", Json(item.id)},
                      {"ref", Json(item.ref)},
                      {"label", Json(item.label)},
                      {"category", Json(item.category)}});
  if (item.kind) o.set("kind", Json(*item.kind));
  Json keywords = Json::array();
  for (const auto& k : item.keywords) keywords.push(Json(k));
  o.set("keywords", keywords);
  if (item.art) {
    const ShapeArt& s = item.art->shape;
    Json art = Json::object();
    if (s.body) art.set("body", Json(*s.body));
    if (s.view_box) art.set("viewBox", Json(*s.view_box));
    if (s.base) art.set("base", Json(*s.base));
    if (s.width) art.set("width", Json(*s.width));
    if (s.height) art.set("height", Json(*s.height));
    if (item.art->kind) art.set("kind", Json(*item.art->kind));
    if (s.label_inside) art.set("labelPosition", Json("inside"));
    if (!s.fill_colors.empty() || !s.stroke_colors.empty()) {
      Json colors = Json::object();
      Json fill = Json::array(), stroke = Json::array();
      for (const auto& c : s.fill_colors) fill.push(Json(c));
      for (const auto& c : s.stroke_colors) stroke.push(Json(c));
      if (!s.fill_colors.empty()) colors.set("fill", fill);
      if (!s.stroke_colors.empty()) colors.set("stroke", stroke);
      art.set("colors", colors);
    }
    art.set("label", Json(item.art->label));
    o.set("art", art);
  }
  if (item.description) o.set("description", Json(*item.description));
  return o;
}

// ── kind facts ─────────────────────────────────────────────────────────────────────────────────

namespace {

/// `alias:id` split at its first colon; nullopt without one.
std::optional<std::pair<std::string_view, std::string_view>> split_ref(std::string_view ref) {
  auto dot = ref.find(':');
  if (dot == std::string_view::npos || dot == 0 || dot + 1 == ref.size()) return std::nullopt;
  return std::pair{ref.substr(0, dot), ref.substr(dot + 1)};
}

/// `specs` with those of `more` whose names it does not have yet.
void add_specs(std::vector<FactSpec>& specs, std::vector<FactSpec> more) {
  for (auto& spec : more)
    if (!find_fact_spec(specs, spec.name)) specs.push_back(std::move(spec));
}

/// The facts of the manifest entry `alias:id` in `member` (`kinds`, `shapes` or `relationships`).
std::vector<FactSpec> entry_facts(const LibraryLookup& library, std::string_view ref, const char* member) {
  auto parts = split_ref(ref);
  if (!parts || !library) return {};
  const Json* lib = library(parts->first);
  const Json* entries = lib ? lib->get(member) : nullptr;
  const Json* entry = entries && entries->is_object() ? entries->get(std::string(parts->second)) : nullptr;
  return entry && entry->is_object() ? read_fact_specs(entry->get("facts")) : std::vector<FactSpec>{};
}

/// The first library kind in a lineage whose library `library` finds: its alias, or empty.
std::string_view library_alias(std::span<const std::string> lineage, const LibraryLookup& library) {
  for (const auto& kind : lineage)
    if (auto parts = split_ref(kind); parts && library && library(parts->first)) return parts->first;
  return {};
}

/// The library alias of the first library kind in a lineage, found or not; empty when none.
std::string_view any_library_alias(std::span<const std::string> lineage) {
  for (const auto& kind : lineage)
    if (auto parts = split_ref(kind)) return parts->first;
  return {};
}

}  // namespace

std::string quote_list(const std::vector<std::string>& words) {
  std::string out;
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (i) out += i + 1 == words.size() ? " or " : ", ";
    out += words[i];
  }
  return out;
}

std::vector<FactSpec> read_fact_specs(const Json* facts) {
  std::vector<FactSpec> out;
  if (!facts || !facts->is_object()) return out;
  for (const auto& [name, f] : members(facts)) {
    if (!f.is_object() || !is_name(name) || is_reserved_fact_name(name)) continue;
    FactSpec spec;
    spec.name = name;
    const Json* values = f.get("values");
    if (values && values->is_array()) {
      spec.type = FactType::Values;
      for (const auto& v : values->as_array())
        if (const std::string* w = string_of(&v); w && is_name(*w)) spec.values.push_back(*w);
      if (spec.values.empty()) continue;
    } else if (const std::string* t = string_of(f.get("type"))) {
      if (*t == "bool") spec.type = FactType::Bool;
      else if (*t == "text") spec.type = FactType::Text;
      else if (*t == "element") spec.type = FactType::Element;
      else if (*t == "elements") spec.type = FactType::Elements;
      else continue;
    } else {
      continue;
    }
    if (const Json* d = f.get("default")) {
      if (d->is_bool() && spec.type == FactType::Bool) spec.default_value = d->as_bool() ? "true" : "false";
      else if (const std::string* text = string_of(d); text && spec.type != FactType::Bool &&
                                                       spec.type != FactType::Element && spec.type != FactType::Elements)
        if (spec.type != FactType::Values ||
            std::find(spec.values.begin(), spec.values.end(), *text) != spec.values.end())
          spec.default_value = *text;
    }
    if (const std::string* d = string_of(f.get("description"))) spec.description = *d;
    out.push_back(std::move(spec));
  }
  return out;
}

std::string look_message(std::string_view owner, bool relationship, std::string_view entry) {
  // A key of the other item's list only: following the usual advice would style nothing.
  const std::string key(entry.substr(0, entry.find(' ')));
  const auto& own = relationship ? relationship_style_keys() : element_style_keys();
  if (std::ranges::find(own, key) == own.end())
    return "\"" + key + "\" is " + (relationship ? "an element's" : "a line's") +
           " look, not a clause: it goes in a style rule for " + (relationship ? "an element" : "a line");
  if (relationship)
    return "A line's look goes in a style rule: name the line (`name = a -> b`) and write style name { " +
           std::string(entry) + " }";
  return "An element's look goes in a style rule that names it: write style " + std::string(owner) + " { " +
         std::string(entry) + " }";
}

bool is_reserved_fact_name(std::string_view name) {
  return is_clause_keyword(name) || is_style_key(name);
}

bool is_style_key(std::string_view name) {
  const auto& element = element_style_keys();
  const auto& line = relationship_style_keys();
  return std::ranges::find(element, name) != element.end() || std::ranges::find(line, name) != line.end();
}

std::vector<std::string> fact_words(const FactSpec& spec) {
  if (spec.type == FactType::Values) return spec.values;
  if (spec.type == FactType::Bool) return {"true", "false"};
  return {};
}

std::vector<FactSpec> element_fact_specs(const std::vector<KindDef>& kinds, std::string_view kind,
                                         const LibraryLookup& library, const KindBaseResolver& bases) {
  std::vector<FactSpec> out;
  for (const auto& k : kind_lineage(kinds, kind, bases)) {
    // A library kind, or a library shape that says which kind it draws (`team.store`).
    add_specs(out, entry_facts(library, k, "kinds"));
    add_specs(out, entry_facts(library, k, "shapes"));
  }
  return out;
}

std::vector<FactSpec> relationship_fact_specs(const Model& model, const Relationship& relationship,
                                              const LibraryLookup& library, const KindBaseResolver& bases) {
  if (relationship.kind) {
    const std::string root = relationship_kind_root(model.kinds, *relationship.kind);
    return entry_facts(library, root, "relationships");
  }
  const Element* source = model.elements.find(relationship.source.element);
  if (!source) return {};
  return plain_line_fact_specs(kind_lineage(model.kinds, source->written_kind(), bases), library);
}

std::vector<FactSpec> plain_line_fact_specs(std::span<const std::string> source_lineage, const LibraryLookup& library) {
  if (!library) return {};
  std::string_view alias = library_alias(source_lineage, library);
  if (alias.empty()) return {};
  const Json* plain = library(alias)->get("plainRelationship");
  return plain && plain->is_object() ? read_fact_specs(plain->get("facts")) : std::vector<FactSpec>{};
}

namespace {

/// Checks items' facts against what their kinds declare, remembering per kind what does not
/// depend on the item: a BPMN document has many items of a few kinds.
class FactChecker {
 public:
  FactChecker(const Model& model, const LibraryLookup& library, const KindBaseResolver& bases,
              const std::function<bool(std::string_view alias)>& skip, std::vector<FactProblem>& out)
      : model_(model), library_(library), bases_(bases), skip_(skip), out_(out) {}

  /// Reports facts named like style keys too, which lowering otherwise reports: for an edit
  /// that is not in the text yet.
  FactChecker& reporting_looks() {
    looks_ = true;
    return *this;
  }

  /// Values the caller has reported as quoted otherwise than the kind takes.
  void misquoted(const MisquotedValue& m) { misquoted_ = &m; }

  void element(const Element& e) {
    if (e.facts.empty()) return;
    const Entry& entry = element_entry(e.written_kind());
    if (entry.checked) check(e.id, false, e.facts, entry, e.parent);
    else if (looks_) check_looks(e.id, false, e.facts);
  }

  void relationship(const Relationship& r) {
    if (r.facts.empty()) return;
    const Element* source = model_.elements.find(r.source.element);
    const Entry* entry = nullptr;
    if (r.kind) {
      entry = &relationship_entry(*r.kind);
    } else {
      entry = &plain_entry(source ? source->written_kind() : std::string());
    }
    if (entry->checked) check(r.id, true, r.facts, *entry, source ? source->parent : std::nullopt);
    else if (looks_) check_looks(r.id, true, r.facts);
  }

 private:
  struct Entry {
    bool checked = false;
    std::vector<FactSpec> specs;
    std::string what;  // names the item's kind in messages
    std::string note;  // after an unknown fact's message
  };

  // Whether to check an item whose kind's lineage is `lineage`: one from a library `library`
  // finds and `skip` does not skip, or, without `skip`, one from no library at all.
  bool checked(std::span<const std::string> lineage) const {
    std::string_view any = any_library_alias(lineage);
    if (any.empty()) return !skip_;
    if (!library_ || !library_(any)) return false;
    return !(skip_ && skip_(any));
  }

  const Entry& element_entry(const std::string& kind) {
    auto it = elements_.find(kind);
    if (it != elements_.end()) return it->second;
    Entry e;
    e.checked = checked(kind_lineage(model_.kinds, kind, bases_));
    if (e.checked) e.specs = element_fact_specs(model_.kinds, kind, library_, bases_);
    e.what = "Kind " + kind;
    return elements_.emplace(kind, std::move(e)).first->second;
  }

  const Entry& relationship_entry(const std::string& kind) {
    auto it = relationships_.find(kind);
    if (it != relationships_.end()) return it->second;
    Entry e;
    const std::string root = relationship_kind_root(model_.kinds, kind);
    const std::string lineage[] = {root};
    e.checked = checked(lineage);
    if (e.checked) e.specs = entry_facts(library_, root, "relationships");
    e.what = kind == kAsyncKind ? "An async line (->>)" : "Relationship kind " + kind;
    return relationships_.emplace(kind, std::move(e)).first->second;
  }

  // A plain line takes the `plainRelationship` facts of its source's library.
  const Entry& plain_entry(const std::string& source_kind) {
    auto it = plain_.find(source_kind);
    if (it != plain_.end()) return it->second;
    Entry e;
    const auto lineage = source_kind.empty() ? std::vector<std::string>{}
                                             : kind_lineage(model_.kinds, source_kind, bases_);
    e.checked = checked(lineage);
    if (e.checked) e.specs = plain_line_fact_specs(lineage, library_);
    e.what = "A plain line from " + (source_kind.empty() ? std::string("an element") : source_kind);
    e.note = "; a plain line takes the facts of its source's library";
    return plain_.emplace(source_kind, std::move(e)).first->second;
  }

  void check(const std::string& owner, bool relationship, const Facts& facts, const Entry& entry,
             const std::optional<ElementId>& scope) {
    const std::vector<FactSpec>& specs = entry.specs;
    for (std::size_t i = 0; i < facts.size(); ++i) {
      const Fact& f = facts[i];
      auto add = [&](std::optional<std::size_t> value, bool error, std::string message, bool statement = false) {
        out_.push_back({owner, relationship, i, value, error, statement, std::move(message), std::nullopt});
      };
      // A look written as a clause: lowering reports it as one, and no fact can have its name.
      if (is_style_key(f.name)) {
        if (looks_) add(std::nullopt, true, fact_look_message(owner, relationship, f));
        continue;
      }
      const FactSpec* spec = find_fact_spec(specs, f.name);
      if (!spec) {
        std::vector<std::string> names;
        for (const auto& s : specs) names.push_back(s.name);
        std::string message = entry.what + " has no fact \"" + f.name + "\"";
        auto near = closest(f.name, names);
        if (near) message += "; did you mean " + *near + "?";
        message += names.empty() ? std::string(": it declares none") : "; its facts are " + quote_list(names);
        add(std::nullopt, false, message + entry.note, !near);
        continue;
      }
      // The last value the kind takes counts, as for every clause written twice.
      std::optional<std::size_t> last_taken;
      for (std::size_t v = 0; v < f.values.size(); ++v) {
        const std::string& value = f.values[v];
        if (misquoted_ && *misquoted_ && (*misquoted_)(owner, relationship, f.name, v)) continue;  // not taken
        const std::size_t problems = out_.size();
        switch (spec->type) {
          case FactType::Values:
          case FactType::Bool: {
            const bool word = f.value_kind == FactValueKind::Word;
            if (word && (spec->type == FactType::Bool ? value == "true" || value == "false"
                                                      : std::ranges::find(spec->values, value) != spec->values.end()))
              break;
            auto words = fact_words(*spec);
            std::string message = "\"" + f.name + "\" is " + quote_list(words) + ", not " +
                                  (f.value_kind == FactValueKind::Text ? "\"" + value + "\"" : value);
            if (word)
              if (auto near = closest(value, words)) message += "; did you mean " + *near + "?";
            add(v, false, std::move(message));
            break;
          }
          case FactType::Text:
            if (f.value_kind != FactValueKind::Text)
              add(v, false, "\"" + f.name + "\" is a text in quotes: " + f.name + " \"" + value + "\"");
            break;
          case FactType::Element:
          case FactType::Elements: {
            if (f.value_kind == FactValueKind::Text) {
              add(v, false, "\"" + f.name + "\" names an element, not a text: " + f.name + " " + value);
              break;
            }
            // An element value is a full id once resolved; a word from a library the core did not
            // know is looked up from the item's scope outwards, as names are.
            bool found = model_.elements.contains(value);
            for (std::string at = scope.value_or(""); !found && !at.empty();) {
              found = model_.elements.contains(at + "." + value);
              auto dot = at.rfind('.');
              at = dot == std::string::npos ? std::string() : at.substr(0, dot);
            }
            if (!found) add(v, true, "No element \"" + value + "\" for \"" + f.name + "\"");
            break;
          }
        }
        if (out_.size() == problems) last_taken = v;
      }
      if (spec->type == FactType::Elements || f.values.size() < 2) continue;
      const std::size_t counted = last_taken.value_or(f.values.size() - 1);
      const std::string which = counted + 1 == f.values.size() ? "the last one counts"
                                                               : "the last one it takes counts";
      for (std::size_t v = 1; v < f.values.size(); ++v) {
        add(v, false, "\"" + f.name + "\" is written more than once: " + which);
        out_.back().counted = counted;
      }
    }
  }

  // The facts of an item whose kind's facts are not known, for looks alone.
  void check_looks(const std::string& owner, bool relationship, const Facts& facts) {
    for (std::size_t i = 0; i < facts.size(); ++i)
      if (is_style_key(facts[i].name))
        out_.push_back(
            {owner, relationship, i, std::nullopt, true, false, fact_look_message(owner, relationship, facts[i]), std::nullopt});
  }

  static std::string fact_look_message(const std::string& owner, bool relationship, const Fact& f) {
    std::string entry = f.name;
    if (!f.values.empty())
      entry += " " + (f.value_kind == FactValueKind::Text ? "\"" + f.values.front() + "\"" : f.values.front());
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

}  // namespace

std::vector<FactProblem> fact_problems(const Model& model, const LibraryLookup& library, const KindBaseResolver& bases,
                                       const std::function<bool(std::string_view alias)>& skip,
                                       const MisquotedValue& misquoted) {
  std::vector<FactProblem> out;
  FactChecker checker(model, library, bases, skip, out);
  checker.misquoted(misquoted);
  for (const auto& e : model.elements) checker.element(e);
  for (const auto& r : model.relationships) checker.relationship(r);
  return out;
}

void keep_counted_values(Model& model, std::span<const FactProblem> problems) {
  // A fact written n times has n - 1 such problems: the first collapses it, the rest find it kept.
  auto needs = [](const Facts& facts, const FactProblem& p) {
    return p.fact < facts.size() && facts[p.fact].values.size() > 1 && *p.counted < facts[p.fact].values.size();
  };
  auto keep = [](Facts& facts, const FactProblem& p) {
    auto& values = facts[p.fact].values;
    values = {std::move(values[*p.counted])};
  };
  for (const auto& p : problems) {
    if (!p.counted) continue;
    if (p.relationship) {
      const Relationship* r = model.relationships.find(p.owner);
      if (!r || !needs(r->facts, p)) continue;
      Relationship updated = *r;
      keep(updated.facts, p);
      model.relationships.set(p.owner, std::move(updated));
    } else {
      const Element* e = model.elements.find(p.owner);
      if (!e || !needs(e->facts, p)) continue;
      Element updated = *e;
      keep(updated.facts, p);
      model.elements.set(p.owner, std::move(updated));
    }
  }
}

std::optional<dsl::ParseOptions> parse_options(std::shared_ptr<const LibrarySet> set) {
  if (!set || std::ranges::all_of(set->libraries(), [](const ResolvedLibrary& l) { return builtin_bundle(l.use.name); }))
    return std::nullopt;
  dsl::ParseOptions options;
  options.libraries = [set](std::string_view alias) { return set->library(alias); };
  options.kind_bases = set->kind_bases();
  return options;
}

std::vector<FactProblem> fact_problems(const Model& model, const LibrarySet& set) {
  return fact_problems(model, set.lookup(), set.kind_bases(), [&](std::string_view alias) {
    for (const auto& l : set.libraries())
      if (l.use.alias == alias) return builtin_bundle(l.use.name) != nullptr;
    return false;
  });
}

// The edited item keeps its id, and the kinds and the elements its facts may name are the
// model's: checking it alone against the model as it is gives the answer, without a copy.
std::vector<FactProblem> edited_fact_problems(const Model& model, const Element& edited, const LibrarySet& set) {
  std::vector<FactProblem> out;
  const auto lookup = set.lookup();
  const auto bases = set.kind_bases();
  const std::function<bool(std::string_view)> none;
  FactChecker(model, lookup, bases, none, out).reporting_looks().element(edited);
  return out;
}

std::vector<FactProblem> edited_fact_problems(const Model& model, const Relationship& edited, const LibrarySet& set) {
  std::vector<FactProblem> out;
  const auto lookup = set.lookup();
  const auto bases = set.kind_bases();
  const std::function<bool(std::string_view)> none;
  FactChecker(model, lookup, bases, none, out).reporting_looks().relationship(edited);
  return out;
}

std::string facts_hint(std::span<const FactSpec> specs) {
  std::string out;
  for (const auto& spec : specs) {
    if (!out.empty()) out += "; ";
    out += spec.name + ": ";
    switch (spec.type) {
      case FactType::Text: out += "a text in quotes"; break;
      case FactType::Element: out += "an element"; break;
      case FactType::Elements: out += "elements, one per line"; break;
      case FactType::Values:
      case FactType::Bool: out += quote_list(fact_words(spec)); break;
    }
  }
  return out;
}

std::vector<ElementFactChoices> element_fact_choices(const Model& model, const Element& element,
                                                     const LibrarySet& set) {
  std::vector<ElementFactChoices> out;
  const KindBaseResolver bases = set.kind_bases();
  auto label = [](const Element& e) {
    const bool named = !e.name.empty() && e.name != last_name(e.id);
    return named ? e.name + " (" + e.id + ")" : e.id;
  };
  for (const auto& spec : element_fact_specs(model.kinds, element.written_kind(), set.lookup(), bases)) {
    if (spec.type != FactType::Element) continue;
    ElementFactChoices& choices = out.emplace_back();
    choices.fact = spec.name;
    choices.description = spec.description;
    const bool deployed_only = c4_offers_deployed_only(model, element, spec.name);
    for (const auto& e : model.elements)
      if (e.id != element.id && (!deployed_only || c4_deployable(model, bases, e)))
        choices.elements.push_back({e.id, label(e)});
    // What is written, when it is not offered, so a picker does not show the fact as unsaid.
    const Fact* written = find_fact(element.facts, spec.name);
    if (!written || written->values.empty()) continue;
    const std::string& value = written->values.back();  // the one that counts
    if (std::ranges::find(choices.elements, value, &ElementFactChoices::Option::id) != choices.elements.end()) continue;
    const Element* named = model.elements.find(value);
    choices.elements.push_back({value, named ? label(*named) : value, false});
  }
  return out;
}

void mark_element_facts(const Model& model, const Element& existing, Element& updated, const LibrarySet& set) {
  if (updated.facts == existing.facts) return;
  const auto specs = element_fact_specs(model.kinds, updated.written_kind(), set.lookup(), set.kind_bases());
  for (auto& fact : updated.facts) {
    const FactSpec* spec = find_fact_spec(specs, fact.name);
    if (!spec || (spec->type != FactType::Element && spec->type != FactType::Elements)) continue;
    if (fact.value_kind != FactValueKind::Word || fact.values.empty()) continue;
    if (std::ranges::all_of(fact.values, [&](const std::string& v) { return model.elements.contains(v); }))
      fact.value_kind = FactValueKind::Element;
  }
}

std::string_view table_drawn(const std::vector<KindDef>& kinds, const std::string& kind,
                             const KindResolver& library_kinds) {
  auto as_table = [](std::string_view shape) -> std::string_view {
    if (shape == "table") return "table";
    if (shape == "row") return "row";
    return {};
  };
  const KindDef* step = find_kind(kinds, kind);
  // Bounded: a cycle of kinds is reported elsewhere.
  for (std::size_t n = 0; step && n <= kinds.size(); ++n) {
    if (step->shape) return as_table(*step->shape);
    if (!step->base) return {};
    step = find_kind(kinds, *step->base);
  }
  const std::string root = kind_root(kinds, kind);
  if (root.find(':') == std::string::npos || !library_kinds) return {};
  const std::optional<KindArt> art = library_kinds(root);
  if (!art) return {};
  // The base shape it is drawn on: its outline, which its own library shape may give, else its shape.
  if (art->outline) return as_table(*art->outline);
  return art->shape ? as_table(*art->shape) : std::string_view{};
}

std::optional<std::vector<std::string>> manifest_kind_compartments(const Json& manifest, std::string_view id) {
  const Json* found = manifest.get("kinds");
  const Json* kinds = found && found->is_object() ? found : nullptr;
  const Json* k = kinds ? kinds->get(id) : nullptr;
  if (!k || !k->is_object()) {
    // A shape that draws a kind has that kind's compartments.
    const Json* shapes = manifest.get("shapes");
    const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
    const std::string* drawn = shape && shape->is_object() ? string_of(shape->get("kind")) : nullptr;
    k = drawn && kinds ? kinds->get(*drawn) : nullptr;
    // One that draws a built-in kind (c4's `person`) has none, as that kind has none.
    if (drawn && (!k || !k->is_object()) && kind_shape(*drawn)) return std::vector<std::string>{};
    if (!k || !k->is_object()) return std::nullopt;
  }
  // Up the kinds it is built on, then each one's compartments from the top down; one repeated
  // keeps the base's place, as LibrarySet::kind has it. Bounded, so a cycle ends.
  std::vector<const Json*> line{k};
  for (std::size_t steps = kinds->as_object().size(); steps > 0; --steps) {
    const std::string* up = string_of(line.back()->get("kind"));
    const Json* parent = up ? kinds->get(*up) : nullptr;
    if (!parent || !parent->is_object() || std::ranges::find(line, parent) != line.end()) break;
    line.push_back(parent);
  }
  std::vector<std::string> out;
  for (auto it = line.rbegin(); it != line.rend(); ++it)
    if (const Json* list = (*it)->get("compartments"); list && list->is_array())
      for (const Json& entry : list->as_array())
        if (const std::string* name = compartment_entry_name(entry);
            name && is_compartment_name(*name) && std::ranges::find(out, *name) == out.end())
          out.push_back(*name);
  return out;
}

std::optional<std::vector<std::string>> kind_compartments(const std::vector<KindDef>& kinds, const std::string& kind,
                                                          const KindResolver& library_kinds) {
  std::vector<std::string> out = declared_compartments(kinds, kind);
  // The kind the declared ones come down to.
  std::string root = kind;
  for (std::size_t n = 0; n <= kinds.size(); ++n) {
    const KindDef* def = find_kind(kinds, root);
    if (!def) break;
    if (!def->base) return out;
    root = *def->base;
  }
  if (find_kind(kinds, root)) return out;  // a cycle of bases
  if (root.find(':') == std::string::npos) {
    if (!kind_shape(root)) return std::nullopt;  // not a built-in kind
    return out;
  }
  std::optional<KindArt> art = library_kinds ? library_kinds(root) : std::nullopt;
  if (!art) return std::nullopt;
  std::vector<std::string> names;
  for (const auto& c : art->compartments) names.push_back(c.name);
  for (auto& name : out)
    if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(std::move(name));
  return names;
}

namespace {

/// `category` or `arc` when `shape` is that base shape, else empty.
std::string_view as_set(std::string_view shape) {
  return shape == "category" ? "category" : shape == "arc" ? "arc" : "";
}

/// The base shape each element is drawn as, where it is `category` or `arc`, as the renderer works
/// it out: its own shape or a style block's, then its declared kinds', then its library kind's
/// outline; a library shape by the base shape it is drawn on. Empty for any other. This runs on
/// every check of a document that uses a library with sets (the er library), so what depends only
/// on a kind or a shape is worked out once per kind or shape, and an element is copied only when
/// a style block sets a shape.
class SetShapes {
 public:
  SetShapes(const Model& model, const LibrarySet& set) : model_(model), set_(set) {
    if (std::ranges::any_of(model.styles, [](const StyleRule& r) { return r.style.find("shape") != nullptr; }))
      // Style blocks reach library kinds through their lineage, as resolve_view matches them.
      rules_.emplace(model.styles, model.kinds, [&set](const std::string& kind) -> std::optional<std::string> {
        const auto art = set.kind(kind);
        return art ? art->base : std::nullopt;
      });
  }

  std::string_view of(const Element& written) {
    // An own base shape is what it is drawn as: no style block or kind changes it.
    if (written.shape && written.shape->find(':') == std::string::npos) return as_set(*written.shape);
    if (rules_) {
      Element e = written;
      apply_rule_shape(*rules_, e);  // a style block's shape, before the kind's
      return resolve(e);
    }
    if (written.shape) return shape_base(*written.shape);
    auto it = by_kind_.find(written.kind);
    if (it == by_kind_.end()) {
      Element e;  // the kind alone decides
      e.kind = written.kind;
      it = by_kind_.emplace(written.kind, resolve(e)).first;
    }
    return it->second;
  }

 private:
  // `e` after its style blocks: its declared kinds, then its library kind or shape.
  std::string_view resolve(Element& e) {
    apply_declared_kind(model_.kinds, e);
    if (e.shape) return shape_base(*e.shape);
    if (e.kind.find(':') == std::string::npos) return "";
    auto it = library_kinds_.find(e.kind);
    if (it == library_kinds_.end()) {
      std::string_view found;
      if (const auto art = set_.kind(e.kind))
        found = art->outline ? as_set(*art->outline) : art->shape ? shape_base(*art->shape) : std::string_view{};
      it = library_kinds_.emplace(e.kind, found).first;
    }
    return it->second;
  }

  // A base shape as it is, a library shape by the base shape it is drawn on.
  std::string_view shape_base(const std::string& shape) {
    if (shape.find(':') == std::string::npos) return as_set(shape);
    auto it = library_shapes_.find(shape);
    if (it == library_shapes_.end()) {
      const auto art = set_.art(shape);
      it = library_shapes_.emplace(shape, art && art->shape.base ? as_set(*art->shape.base) : "").first;
    }
    return it->second;
  }

  const Model& model_;
  const LibrarySet& set_;
  std::optional<RuleIndex> rules_;
  std::map<std::string, std::string_view, std::less<>> by_kind_, library_kinds_, library_shapes_;
};

/// What a category set or an exclusive arc cannot draw as written: an element in one, a line in
/// a set that does not end on the element the set's lines share, an arc whose lines share no
/// element or that has one line, and a line ending on an arc. Each is a warning, at the element
/// or the line, with what to write instead.
void set_problems(const Model& model, const LibrarySet& set, std::vector<UnknownReference>& out) {
  // Most documents have no set or arc: only when a shape (an element's, a declared kind's or a
  // style block's) says `category` or `arc`, or a library draws one, is each element's shape
  // worked out, as the renderer does.
  auto literal = [](const std::optional<std::string>& shape) { return shape && (*shape == "category" || *shape == "arc"); };
  const bool any = set.draws_sets() ||
                   std::ranges::any_of(model.elements, [&](const Element& e) { return literal(e.shape); }) ||
                   std::ranges::any_of(model.kinds, [&](const KindDef& k) { return literal(k.shape); }) ||
                   std::ranges::any_of(model.styles, [&](const StyleRule& r) {
                     const std::string* shape = r.style.find("shape");
                     return shape && literal(*shape);
                   });
  if (!any) return;
  std::map<std::string, std::string_view, std::less<>> sets;  // id → "category" or "arc"
  SetShapes shapes(model, set);
  for (const auto& e : model.elements)
    if (const std::string_view shape = shapes.of(e); !shape.empty()) sets.emplace(e.id, shape);
  if (sets.empty()) return;
  auto what = [](std::string_view shape) {
    return shape == "category" ? std::string("a category set") : std::string("an exclusive arc");
  };
  auto warn = [&](const std::string& id, bool line, std::string note) {
    UnknownReference u{id, false, {}, {}, line};
    u.note = std::move(note);
    out.push_back(std::move(u));
  };
  for (const auto& e : model.elements)
    for (const auto& g : e.member_of)
      if (auto it = sets.find(g); it != sets.end())
        warn(e.id, false,
             "\"" + g + "\" is " + what(it->second) + ", which holds lines, not elements: write `in " + g +
                 "` on a line of \"" + e.id + "\"");
  // One with elements inside it is drawn as their container, not from its lines.
  std::set<std::string_view, std::less<>> containers;
  // A port sits on its owner's edge and does not make it a container (layout and the renderer).
  std::optional<KindBaseResolver> bases;  // only once an element is inside a set
  for (const auto& e : model.elements) {
    if (!e.parent || !sets.count(*e.parent)) continue;
    if (!bases) bases = set.kind_bases();
    if (!is_port_kind(model.kinds, e.kind, *bases)) containers.insert(*e.parent);
  }
  for (const auto& id : containers)
    warn(std::string(id), false,
         "\"" + std::string(id) + "\" is " + what(sets.find(id)->second) +
             " with elements inside it, so it is drawn as their container, not from its lines: move them out of "
             "it, or give it another shape");
  std::map<std::string, std::vector<const Relationship*>, std::less<>> lines;
  for (const auto& r : model.relationships) {
    for (const auto& g : r.member_of) {
      auto it = sets.find(g);
      if (it == sets.end()) continue;
      if (line_in(r, g)) lines[g].push_back(&r);
      else if (it->second == "category")  // a line ending on an arc is warned about below
        warn(r.id, true,
             "This line ends on \"" + g + "\", a category set it is in: take `in " + g +
                 "` off it; the set draws its stem itself");
    }
    for (const ElementId* end : {&r.source.element, &r.target.element})
      if (auto it = sets.find(*end); it != sets.end() && it->second == "arc")
        warn(r.id, true, "\"" + *end + "\" is an exclusive arc, which is drawn across lines: a line cannot end on it");
  }
  for (const auto& [id, shape] : sets) {
    if (containers.count(id)) continue;
    const auto it = lines.find(id);
    const std::vector<const Relationship*> none;
    const auto& members = it == lines.end() ? none : it->second;
    if (shape == "category") {
      const auto end = shared_end(members);
      if (!end) {
        warn(id, false, "A category set is drawn from its lines, so it is drawn alone: write `in " + id + "` on the lines between its supertype and its subtypes");
        continue;
      }
      for (const Relationship* r : members)
        if ((end->target ? r->target.element : r->source.element) != end->element)
          warn(r->id, true,
               "The lines in category set \"" + id + "\" share their " + (end->target ? "target" : "source") + " \"" +
                   end->element + "\", and this one does not end on it, so it is drawn apart from the set: make it end on \"" +
                   end->element + "\", or put it in another set");
      continue;
    }
    if (members.size() < 2) {
      warn(id, false, "An exclusive arc is drawn across two lines or more: write `in " + id + "` on its lines");
      continue;
    }
    if (!common_end(members))
      warn(id, false, "The lines in exclusive arc \"" + id + "\" share no element, so it is not drawn: an arc's lines all end on one");
  }
}

}  // namespace

std::string KindMiss::message(std::string_view ref, std::string_view element, std::string_view declared) const {
  const std::string quoted = "\"" + std::string(ref) + "\"";
  switch (why) {
    case Why::Renamed:
      return quoted + " was renamed: write " + now;
    case Why::Relationship:
      return quoted + " is a relationship kind: write it in an arrow, as a -[" + std::string(ref) + "]-> b";
    case Why::Shape:
      return quoted + " is a shape, not a kind: " +
             (element.empty() ? "build `kind " + std::string(declared) + " = <the kind it draws> { shape " +
                                    std::string(ref) + " }`"
                              : "write the kind it draws, and `style " + std::string(element) + " { shape " +
                                    std::string(ref) + " }`");
    case Why::Unknown:
      break;
  }
  return "No kind " + quoted + " in its library" + (now.empty() ? "" : "; did you mean " + now + "?");
}

std::optional<KindMiss> kind_miss(const Json& lib, std::string_view alias, std::string_view id, bool declared) {
  auto entry = [&](const char* section) -> const Json* {
    const Json* all = lib.get(section);
    const Json* e = all && all->is_object() ? all->get(id) : nullptr;
    return truthy(e) ? e : nullptr;
  };
  // As LibrarySet::has_kind reads it: a kind, or a shape that names the kind it draws.
  if (const Json* k = entry("kinds"); k && k->is_object()) return std::nullopt;
  if (const Json* s = entry("shapes"); s && s->is_object() && truthy(s->get("kind"))) return std::nullopt;
  const bool relationship = entry("relationships") != nullptr;
  if (declared && relationship) return std::nullopt;  // a kind of the library's line
  KindMiss miss;
  if (auto now = declared ? renamed_kind_only(lib, id, alias, "a kind declaration") : renamed_spelling(lib, false, id, alias)) {
    miss.why = KindMiss::Why::Renamed;
    miss.now = std::move(*now);
  } else if (relationship) {
    miss.why = KindMiss::Why::Relationship;
  } else if (entry("shapes") || entry("composites") || truthy(lib.get("open"))) {
    // As LibrarySet::has reads a look: a shape, a composite, or any name of an open library.
    miss.why = KindMiss::Why::Shape;
  } else if (const Json* kinds = lib.get("kinds"); kinds && kinds->is_object()) {
    // Not one that is only built on (bpmn's `event`): it is no kind to write.
    std::vector<std::string_view> ids;
    ids.reserve(kinds->as_object().size());
    for (const auto& [k, entry] : kinds->as_object())
      if (!entry.is_object() || !truthy(entry.get("abstract"))) ids.emplace_back(k);
    if (auto near = closest(id, ids)) miss.now = std::string(alias) + ':' + *near;
  }
  return miss;
}

std::vector<UnknownReference> unknown_references(const Model& model, const LibrarySet& set) {
  std::vector<UnknownReference> out;
  auto in_used_library = [&](const std::string& ref) {
    auto dot = ref.find(':');
    return dot != std::string::npos && set.library(std::string_view(ref).substr(0, dot));
  };
  // An old spelling the library renamed is an error that shows the new one.
  // A style selector or a `kind` declaration names a kind and takes no facts, so it is shown the
  // kind alone.
  auto with_rename = [&](UnknownReference u) {
    const auto dot = u.ref.find(':');
    const Json* lib = dot == std::string::npos ? nullptr : set.library(std::string_view(u.ref).substr(0, dot));
    if (!lib) return u;
    const std::string_view alias = std::string_view(u.ref).substr(0, dot), id = std::string_view(u.ref).substr(dot + 1);
    std::optional<std::string> now;
    if (u.relationship || (!u.style_rule && u.declared_kind.empty())) {
      now = set.renamed(u.ref, u.relationship);
      if (now && !u.kind && !u.relationship) *now += " as the element's kind";
    } else if (u.style_rule) {
      now = renamed_kind_only(*lib, id, alias, "a style rule", true);
    } else if (u.kind) {
      now = renamed_kind_only(*lib, id, alias, "a kind declaration");
    } else if ((now = set.renamed(u.ref, false, true))) {
      // A declared kind's shape: the kind is what it is built on, and takes no facts either.
      const auto full = set.renamed(u.ref);
      const bool loses_facts = full && *full != *now;
      *now = "the kind as its base: kind " + u.declared_kind + " = " + *now + " { … }";
      if (loses_facts) *now += "; a kind declaration takes no facts: its elements are now written " + *full;
    }
    if (now) {
      u.error = true;
      u.note = "\"" + u.ref + "\" was renamed: write " + *now;
    }
    return u;
  };
  // Kinds checked, by the kind: as elements' kinds, then as `kind` declarations' bases.
  std::array<std::map<std::string, std::optional<KindMiss>, std::less<>>, 2> misses;
  auto check = [&](const std::string& element, const std::string& declared, const std::string& ref, bool kind) {
    if (!in_used_library(ref)) return;
    if (kind ? set.has_kind(ref) : set.has(ref)) {
      // A kind that is only built on, such as `bpmn:event`.
      if (std::optional<KindArt> k = kind ? set.kind(ref) : std::nullopt; k && k->abstract && declared.empty()) {
        UnknownReference u{element, true, ref, declared};
        u.error = true;
        u.note = "\"" + ref + "\" is what other kinds are built on; write one of them";
        const auto built = set.kinds_built_on(ref);
        for (std::size_t i = 0; i < built.size(); ++i)
          u.note += (i == 0 ? ": " : i + 1 == built.size() ? " or " : ", ") + built[i];
        out.push_back(std::move(u));
      }
      return;
    }
    if (kind) {
      // Said as lowering says it of a built-in library's kind (an old name, a line's kind, a look,
      // or the closest kind). Worked out once per kind: a misspelt kind is usually on many elements.
      auto& checked = misses[declared.empty() ? 0 : 1];
      auto it = checked.find(ref);
      if (it == checked.end()) {
        const auto dot = ref.find(':');
        const std::string_view alias = std::string_view(ref).substr(0, dot);
        const Json* lib = set.library(alias);
        it = checked
                 .emplace(ref, lib ? kind_miss(*lib, alias, std::string_view(ref).substr(dot + 1), !declared.empty())
                                   : std::nullopt)
                 .first;
      }
      const auto& miss = it->second;
      if (!miss) return;
      UnknownReference u{element, true, ref, declared};
      u.error = miss->error();
      u.note = miss->message(ref, element, declared);
      out.push_back(std::move(u));
      return;
    }
    UnknownReference u = with_rename({element, kind, ref, declared});
    // A `shape` naming what is a kind now (bpmn's `task`, once a shape too).
    if (!u.error && set.has_kind(ref)) {
      u.note = "\"" + ref + "\" is a kind, not a shape: write it as the element's kind";
    }
    out.push_back(std::move(u));
  };
  for (const auto& k : model.kinds) {
    // A declared kind may be a kind of a library's element kind or of its relationship kind.
    if (k.base && !set.has_relationship_kind(*k.base)) check({}, k.name, *k.base, true);
    if (k.shape) check({}, k.name, *k.shape, false);
  }
  // A kind whose elements sit on another element needs `on`, and an element of another kind
  // built on the same base that does sit on one is of that kind: `bpmn:catch … on review` is a
  // `bpmn:boundary`.
  auto check_on = [&](const Element& e) {
    if (!in_used_library(e.kind) || !set.has_kind(e.kind)) return;
    const std::optional<KindArt> k = set.kind(e.kind);
    if (!k || k->abstract || k->sits_on == e.on.has_value()) return;
    UnknownReference u{e.id, true, e.kind, {}};
    if (k->sits_on) {
      u.note = "A " + e.kind + " sits on another element: write `on` and the element's name";
    } else {
      if (!k->base) return;
      for (const auto& sibling : set.kinds_built_on(*k->base)) {
        if (std::optional<KindArt> s = set.kind(sibling); s && s->sits_on) {
          u.note = "A " + e.kind + " on another element is a " + sibling + ": write " + sibling;
          break;
        }
      }
      if (u.note.empty()) return;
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
  const KindResolver library_kinds = [&set](const std::string& ref) { return set.kind(ref); };
  for (const auto& e : model.elements) {
    check(e.id, {}, e.kind, true);
    check_on(e);
    const std::string root = relationship_kind_root(model.kinds, e.kind);
    // A line in a compartment the kind lacks, of a library on disk: the core checks the built-in
    // libraries' kinds and drops those lines, and keeps the lines of kinds it does not know.
    if (!e.compartments.empty()) {
      auto it = compartments_of.find(e.kind);
      if (it == compartments_of.end()) {
        std::optional<std::vector<std::string>> names;
        const auto dot = root.find(':');
        const ResolvedLibrary* lib = nullptr;
        if (dot != std::string::npos)
          for (const auto& l : set.libraries())
            if (l.use.alias == std::string_view(root).substr(0, dot)) lib = &l;
        if (lib && !builtin_bundle(lib->use.name) && set.has_kind(root))
          names = kind_compartments(model.kinds, e.kind, library_kinds);
        const std::string_view drawn = names ? table_drawn(model.kinds, e.kind, library_kinds) : std::string_view{};
        it = compartments_of.emplace(e.kind, KindLines{std::move(names), drawn}).first;
      }
      if (const auto& [names, drawn] = it->second; names) {
        for (const auto& c : e.compartments)
          if (!drawn.empty() || std::find(names->begin(), names->end(), c.name) == names->end()) {
            UnknownReference u{e.id, true, root, {}};
            u.note = no_compartment_message(e.kind, c.name, *names, drawn);
            u.error = true;  // as the text reports it for a built-in library's kind
            out.push_back(std::move(u));
          }
      }
    }
    // A declared kind standing for a library's relationship kind is no element kind.
    if (root != e.kind && set.has_relationship_kind(root))
      out.push_back({e.id, true, root, {}});
    if (e.shape) check(e.id, {}, *e.shape, false);
  }
  for (const auto& r : model.relationships) {
    if (!r.kind) continue;
    // A declared kind's root is the library kind it stands for (`kind weak = uml:aggregates {}`).
    std::string root = relationship_kind_root(model.kinds, *r.kind);
    if (!in_used_library(root)) continue;
    if (set.has_relationship_kind(root)) {
      // A kind whose direction is a fact says it with that fact, not with `<-`.
      if (auto spelled = r.bidirectional ? set.two_way(root) : std::nullopt) {
        UnknownReference u{r.id, false, root, {}, true};
        u.note = "A " + root + " to both ends is written `-[" + *r.kind + "]-> … " + *spelled + "`, not with `<-`";
        out.push_back(std::move(u));
      }
      continue;
    }
    // A declared kind's base the library lacks altogether is reported once, at the declaration.
    if (root != *r.kind && !set.has_kind(root)) continue;
    out.push_back(with_rename({r.id, false, root, {}, true}));
  }
  set_problems(model, set, out);
  c4_problems(model, set, out);
  // The kind a style rule names, in a library on disk: the core checks the built-in libraries'
  // with what it knows of them, and reports these the same way.
  auto on_disk = [&](const std::string& ref) {
    const auto alias = std::string_view(ref).substr(0, ref.find(':'));
    for (const auto& l : set.libraries())
      if (l.use.alias == alias) return !builtin_bundle(l.use.name);
    return false;
  };
  // `theme` is the index in `model.themes` of the theme whose rule this is.
  auto check_rule = [&](const StyleRule& rule, std::size_t i, std::optional<std::size_t> theme) {
    if (!rule.kind) return;
    const std::string root = relationship_kind_root(model.kinds, *rule.kind);
    if (!in_used_library(root)) return;
    auto add = [&](UnknownReference u) {
      if (theme) {
        u.theme = theme;
        u.theme_name = model.themes[*theme].name;
      }
      out.push_back(std::move(u));
    };
    if (rule.target == StyleTarget::Elements && !set.has_relationship_kind(root)) {
      // A kind the library lacks styles nothing; the core cannot tell, not knowing the library.
      // A shape that was a kind once (`c4:container`) is reported with its new spelling.
      if (root == *rule.kind && !set.has_kind(root) && (!set.has(root) || set.renamed(root))) {
        UnknownReference u{*rule.kind, true, root, {}, false, i};
        const std::string alias = root.substr(0, root.find(':') + 1);
        // The library's kinds, and its shapes that say a kind, which work as kinds.
        std::vector<std::string> ids;
        if (const Json* lib = set.library(std::string_view(alias).substr(0, alias.size() - 1))) {
          for (const auto& [id, _] : members(lib->get("kinds"))) ids.push_back(id);
          for (const auto& [id, shape] : members(lib->get("shapes")))
            if (shape.is_object() && truthy(shape.get("kind"))) ids.push_back(id);
        }
        if (auto near = closest(std::string_view(root).substr(alias.size()), ids))
          u.note = "No kind \"" + root + "\" in its library; did you mean " + alias + *near + "?";
        add(with_rename(std::move(u)));
      }
      return;
    }
    if (!on_disk(root)) return;
    if (rule.target == StyleTarget::Relationships) {
      if (set.has_relationship_kind(root)) return;
      // A declared kind's base the library lacks altogether is reported once, at the declaration.
      if (root != *rule.kind && !set.has_kind(root) && !set.has(root)) return;
      UnknownReference u{"relationship " + *rule.kind, true, root, {}, true, i};
      if (set.has_kind(root) || set.has(root)) {
        u.note = "\"" + *rule.kind + "\" is an element kind, not a relationship kind";
      } else {
        // The closest of the library's own lines, as the core suggests for a built-in library.
        const std::string alias = root.substr(0, root.find(':') + 1);
        std::vector<std::string> ids;
        for (const auto& [ref, label] : set.relationship_kinds())
          if (ref.starts_with(alias)) ids.push_back(ref.substr(alias.size()));
        if (auto near = closest(std::string_view(root).substr(alias.size()), ids))
          u.note = "No relationship kind \"" + root + "\" in its library; did you mean " + alias + *near + "?";
      }
      add(std::move(u));
    } else if (!set.has_kind(root) && !set.has(root)) {
      UnknownReference u{*rule.kind, true, root, {}, true, i};
      u.error = true;
      u.note = "A rule for a relationship kind starts with `relationship`: write `style relationship " + *rule.kind +
               " { … }`";
      add(std::move(u));
    }
  };
  for (std::size_t i = 0; i < model.styles.size(); ++i) check_rule(model.styles[i], i, std::nullopt);
  for (std::size_t t = 0; t < model.themes.size(); ++t)
    for (std::size_t i = 0; i < model.themes[t].rules.size(); ++i) check_rule(model.themes[t].rules[i], i, t);
  // A shape a style block draws (`style shop.db { shape c4:database }`).
  for (std::size_t i = 0; i < model.styles.size(); ++i) {
    const std::string* shape = model.styles[i].style.find("shape");
    if (!shape || !in_used_library(*shape) || set.has(*shape)) continue;
    UnknownReference u{model.styles[i].kind.value_or(""), false, *shape, {}, false, i};
    if (const auto now = set.renamed(*shape)) {
      // An old shape-kind is a kind now: the elements take it, with its facts.
      u.error = true;
      u.note = "\"" + *shape + "\" was renamed, and is a kind, not a shape: write its elements as " + *now;
    } else if (set.has_kind(*shape)) {
      u.note = "\"" + *shape + "\" is a kind, not a shape: give the elements that kind";
    }
    out.push_back(std::move(u));
  }
  return out;
}

LibrarySource memory_source(std::vector<std::shared_ptr<const Json>> bundles) {
  auto shared = std::make_shared<std::vector<std::shared_ptr<const Json>>>(std::move(bundles));
  LibrarySource s;
  s.versions = [shared](const std::string& name) {
    std::vector<std::string> out;
    for (const auto& b : *shared)
      if (const std::string* n = string_of(b->get("name")); n && *n == name) out.push_back(js_string(b->get("version")));
    return out;
  };
  s.load = [shared](const std::string& name, const std::string& version) -> std::shared_ptr<const Json> {
    for (const auto& b : *shared) {
      const std::string* n = string_of(b->get("name"));
      if (n && *n == name && js_string(b->get("version")) == version) return b;
    }
    return nullptr;
  };
  return s;
}

LibrarySource builtin_source() {
  // Versions from the table of built-in libraries; a library is parsed only when it is loaded.
  LibrarySource s;
  s.versions = [](const std::string& name) {
    std::vector<std::string> out;
    for (const BuiltinLibraryInfo& b : builtin_libraries())
      if (b.name == name) out.emplace_back(b.version);
    return out;
  };
  s.load = [](const std::string& name, const std::string& version) -> std::shared_ptr<const Json> {
    for (const BuiltinLibraryInfo& b : builtin_libraries())
      if (b.name == name && b.version == version) return builtin_bundle_shared(name);
    return nullptr;
  };
  return s;
}

std::optional<Lockfile> parse_lockfile(std::string_view text) {
  auto json = Json::parse(text);
  if (!json || !json->is_object()) return std::nullopt;
  const Json* version = json->get("lockfileVersion");
  const Json* libraries = json->get("libraries");
  if (!version || !version->is_number() || version->as_number() != 1 || !truthy(libraries)) return std::nullopt;
  Lockfile lock;
  for (const auto& [spec, entry] : members(libraries)) {
    LockedLibrary l;
    l.version = js_string(entry.get("version"));
    l.resolved = js_string(entry.get("resolved"));
    if (const std::string* integrity = string_of(entry.get("integrity"))) l.integrity = *integrity;
    lock.libraries[spec] = l;
  }
  return lock;
}

namespace {
/// Why a built-in library DiaDraw no longer ships is missing, naming the one that replaced it.
std::optional<std::string> retired_builtin(std::string_view name) {
  if (name == "plantuml-gcp")
    return "Library plantuml-gcp was retired: Google Cloud's products are the kinds of the built-in gcp library; "
           "write `use \"gcp@^1\"` (`gcp:cloudrun`, `gcp:cloudsql`, …)";
  if (name == "plantuml-aws")
    return "Library plantuml-aws was retired: AWS's services and resources are the kinds of the built-in aws library; "
           "write `use \"aws@^1\"` (`aws:lambda`, `aws:s3`, …)";
  return std::nullopt;
}
}  // namespace

Resolution resolve_uses(const std::vector<LibraryUse>& uses, const std::vector<LibrarySource>& sources,
                        const Lockfile* lock) {
  std::vector<ResolvedLibrary> resolved;
  std::vector<UnresolvedLibrary> unresolved;
  for (const auto& use : uses) {
    std::string spec = library_spec(use);
    std::shared_ptr<const Json> found;
    if (lock)
      if (auto it = lock->libraries.find(spec); it != lock->libraries.end() && !it->second.version.empty() &&
                                                satisfies(it->second.version, use.range))
        for (const auto& s : sources)
          if ((found = s.load(use.name, it->second.version))) break;
    if (!found)
      for (const auto& s : sources) {
        auto version = max_satisfying(s.versions(use.name), use.range);
        if (version && (found = s.load(use.name, *version))) break;
      }
    if (found) {
      resolved.push_back({use, found});
      continue;
    }
    std::vector<std::string> known;
    for (const auto& s : sources)
      for (auto& v : s.versions(use.name)) known.push_back(std::move(v));
    if (auto retired = known.empty() ? retired_builtin(use.name) : std::nullopt) {
      unresolved.push_back({use, std::move(*retired)});
      continue;
    }
    std::string list;
    for (std::size_t i = 0; i < known.size(); ++i) list += (i ? ", " : "") + known[i];
    unresolved.push_back(
        {use, !known.empty() ? "No installed version of " + use.name + " matches " + use.range + " (have " + list +
                                   "); run `diadraw lib add`"
                             : "Library " + use.name + " is not installed; run `diadraw lib add " + spec + "`"});
  }
  return {LibrarySet(std::move(resolved)), std::move(unresolved)};
}

std::optional<BuiltinKindName> builtin_kind_name(std::string_view name, std::string_view id) {
  const Json* bundle = builtin_bundle(name);
  const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
  const Json* kind = kinds ? kinds->get(id) : nullptr;
  if (!kind || !kind->is_object()) return std::nullopt;
  // As LibrarySet::kind reads them (an empty label counts as none), so Add and a document's resolved kinds agree.
  const Json* label = kind->get("label");
  const Json* hide = kind->get("hideName");
  // kindLabel is inherited from the library's own kind it is built on, as KindArt's is.
  const Json* kind_label = nullptr;
  const Json* k = kind;
  for (int depth = 0; k && k->is_object() && !kind_label && depth < 32; ++depth) {  // a cycle ends
    kind_label = k->get("kindLabel");
    const Json* base = k->get("kind");
    k = base && base->is_string() ? kinds->get(base->as_string()) : nullptr;
  }
  return BuiltinKindName{label && label->is_string() && !label->as_string().empty() ? label->as_string() : title_case(id),
                         hide && hide->is_bool() && hide->as_bool(),
                         kind_label && kind_label->is_bool() && kind_label->as_bool()};
}

}  // namespace dd::library
