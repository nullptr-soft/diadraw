// Port of packages/library/src/manifest.ts: checking a library's manifest, its fragments and
// its licence.

#include "diadraw/library/library.hpp"

#include "diadraw/library/builtin.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/model/json.hpp"
#include "library_json.hpp"

namespace dd::library {

using js::Regex;

namespace {

    /// For a dependency's name written with a dot (`c4.database`, the old spelling): how it is
    /// written now, `c4:database`, as a clause to add to the message; empty for any other name.
    std::string dotted_ref_hint(std::string_view name)
    {
        const auto dot = name.find('.');
        if (dot == std::string_view::npos || name.find(':') != std::string_view::npos) {
            return { };
        }
        std::string now(name);
        now[dot] = ':';
        return "; a dependency's is written " + now;
    }

} // namespace

// ── manifests ──────────────────────────────────────────────────────────────────────────────────

bool is_library_name(std::string_view name)
{
    static const Regex kName("^(@[a-z0-9][a-z0-9._-]*\\/)?[a-z0-9][a-z0-9._-]*$");
    return kName.test(name) && utf16_length(name) <= 214;
}

std::vector<ManifestIssue> validate_manifest(const Json& m)
{
    static const Regex kShapeId("^[A-Za-z_][A-Za-z0-9_]*$");
    std::vector<ManifestIssue> issues;
    auto error = [&](std::string message, std::optional<std::string> path = std::nullopt) {
        issues.push_back(
            { true, std::move(message), path && !path->empty() ? path : std::nullopt });
    };
    auto warn = [&](std::string message, std::optional<std::string> path = std::nullopt) {
        issues.push_back(
            { false, std::move(message), path && !path->empty() ? path : std::nullopt });
    };
    // Without `labelAt`: where a line's label or a port's name goes is the document's (its blocks,
    // or a kind of port it declares), which layout reads alone; check_style_key says so, as it
    // says that `kindText` is the document's.
    auto without_label_at = [](const std::vector<std::string>& all) {
        std::set<std::string, std::less<>> keys(all.begin(), all.end());
        keys.erase("labelAt");
        return keys;
    };
    static const std::set<std::string, std::less<>> kElementKeys
        = without_label_at(element_style_keys());
    static const std::set<std::string, std::less<>> kLineKeys
        = without_label_at(relationship_style_keys());
    // One key of a style or of a fact's look, against the `keys` of an element or a line.
    auto check_style_key
        = [&](const std::string& key, const Json& value, const std::string& path,
              const std::set<std::string, std::less<>>& keys, const std::string& what) {
              if (!value.is_string()) {
                  error("A style value is a string", path);
              } else if (key == "labelAt"
                  || (&keys == &kLineKeys && (key == "align" || key == "verticalAlign"))) {
                  warn("A library does not place labels: where a line's label or a port's name "
                       "goes is the document's "
                          + key + ", in its style blocks"
                          + (key == "labelAt" ? " or its kinds of port" : ""),
                      path);
              } else if (key == "kindText") {
                  warn(std::string("A library does not hide the kind's text: kindText is the "
                                   "document's, in its style blocks")
                          + (path.starts_with("kinds.") || path.find(".kinds.") != std::string::npos
                                  ? "; a kind says whether it draws its label with kindLabel"
                                  : ""),
                      path);
              } else if (!keys.count(key)) {
                  warn("Unknown " + what + " style key \"" + key + "\"", path);
              }
          };
    // A kind's, relationship kind's or theme rule's `style`: an object of string style keys, or
    // null.
    auto check_style = [&](const Json* style, const std::string& path,
                           const std::set<std::string, std::less<>>& keys, const std::string& whose,
                           const std::string& what) {
        if (!style || style->is_null()) {
            return;
        }
        if (!style->is_object()) {
            error(whose + " style is an object of style keys", path + ".style");
            return;
        }
        for (const auto& [key, value] : members(style)) {
            check_style_key(key, value, path + ".style." + key, keys, what);
        }
    };
    // A kind's, relationship kind's or plainRelationship's `facts`: name → {values | type,
    // default?, description?}.
    auto check_facts = [&](const Json* facts, const std::string& path) {
        if (!facts || facts->is_null()) {
            return;
        }
        if (!facts->is_object()) {
            error("facts is an object of fact names", path + ".facts");
            return;
        }
        for (const auto& [name, f] : members(facts)) {
            const std::string at = path + ".facts." + name;
            if (!kShapeId.test(name)) {
                error("Fact name \"" + name + "\" is not an identifier", at);
            } else if (is_style_key(name)) {
                error("\"" + name
                        + "\" is a style key, a look written in a style rule, and cannot be a fact",
                    at);
            } else if (is_reserved_fact_name(name)) {
                error("\"" + name + "\" is a clause of every declaration and cannot be a fact", at);
            }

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
                    if (std::find(words.begin(), words.end(), *w) != words.end()) {
                        error("Value \"" + *w + "\" is listed twice", at + ".values");
                    }
                    words.push_back(*w);
                }
            } else {
                const std::string* t = string_of(type);
                if (!t || (*t != "bool" && *t != "text" && *t != "element" && *t != "elements")) {
                    error("A fact's type is bool, text, element or elements", at + ".type");
                    continue;
                }
                if (*t == "bool") {
                    words = { "true", "false" };
                }
                if ((*t == "element" || *t == "elements") && f.get("default")) {
                    error("An element fact has no default", at + ".default");
                }
            }
            if (const Json* d = f.get("default"); d && !d->is_null()) {
                const std::string* t = string_of(type);
                if (t && *t == "bool") {
                    if (!d->is_bool()) {
                        error("A bool fact's default is true or false", at + ".default");
                    }
                } else if (!d->is_string()) {
                    error("A fact's default is a string", at + ".default");
                } else if (!words.empty()
                    && std::find(words.begin(), words.end(), d->as_string()) == words.end()) {
                    error("Default \"" + d->as_string() + "\" is not one of the fact's values",
                        at + ".default");
                }
            }
            if (const Json* d = f.get("description"); d && !d->is_null() && !d->is_string()) {
                error("description must be a string", at + ".description");
            }
            for (const auto& [key, _] : f.as_object()) {
                if (key != "values" && key != "type" && key != "default" && key != "description") {
                    warn("Unknown fact key \"" + key + "\"", at + "." + key);
                }
            }
        }
    };
    // A fact a kind's notation names must be one the kind declares, when it declares its facts.
    // A fact a relationship kind gives its target (`targetFacts`) is one too: an identifying
    // line's weak entity.
    const auto given = given_facts(m);
    auto check_fact_name = [&](const Json& kind, const std::string& fact, const std::string& at) {
        const Json* facts = kind.get("facts");
        if (facts && facts->is_object() && !facts->get(fact) && !given.count(fact)) {
            warn("The kind declares no fact \"" + fact + "\"", at);
        }
    };
    // The look a fact adds when it holds: `"factStyles": { "identifying": { "dashed": "0" } }`.
    // `facts_of` is the entry that declares the facts: the kind itself, or for a notation's drawing
    // the kind with the drawing laid over it.
    auto check_fact_looks
        = [&](const Json& kind, const Json& facts_of, const std::string& path,
              const std::set<std::string, std::less<>>& keys, const std::string& what) {
              const Json* looks = kind.get("factStyles");
              if (!looks || looks->is_null()) {
                  return;
              }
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
                      check_style_key(key, value, at + "." + key, keys, what);
                  }
                  check_fact_name(facts_of, fact, at);
              }
          };
    if (!m.is_object() && !m.is_array()) {
        error("The manifest is not a JSON object");
        return issues;
    }
    const std::string* name = string_of(m.get("name"));
    if (!name || !is_library_name(*name)) {
        error("name must be lowercase letters, digits, \"-\", \".\" or \"_\", optionally @scope/",
            "name");
    }
    const std::string* version = string_of(m.get("version"));
    if (!version || !is_version(*version)) {
        error("version must be a semver version such as 1.0.0", "version");
    }
    const std::string* license = string_of(m.get("license"));
    if (!license || js_trim(*license).empty()) {
        error("license must be an SPDX licence expression", "license");
    }
    const Json* shapes = m.get("shapes");
    const Json* composites = m.get("composites");
    const Json* kinds = m.get("kinds");
    const Json* fragments = m.get("fragments");
    // The library's kinds by name, the first of a name as Json::get finds it: a walk up the kinds
    // looks one up at every step, and a manifest's object is a list.
    std::unordered_map<std::string_view, const Json*> kind_named;
    for (const auto& [id, k] : members(kinds)) {
        kind_named.emplace(id, &k);
    }
    // The kinds a kind, or a shape that draws a kind, is built on, the nearest first, up to one
    // met already: a kind built on itself is an error of its own.
    auto kinds_above = [&](const Json& entry) {
        std::vector<const Json*> bases;
        std::unordered_set<const Json*> seen { &entry };
        const Json* at = &entry;
        while (true) {
            const std::string* up = string_of(at->get("kind"));
            const auto named = up ? kind_named.find(*up) : kind_named.end();
            const Json* parent = named == kind_named.end() ? nullptr : named->second;
            if (!parent || !parent->is_object() || !seen.insert(parent).second) {
                break;
            }
            bases.push_back(parent);
            at = parent;
        }
        return bases;
    };
    // The compartments of the kind a shape draws and of the kinds above it, worked out once for
    // each kind that shapes draw: a set of icons has many shapes of one kind.
    std::unordered_map<const Json*, std::set<std::string, std::less<>>> compartments_from;
    auto compartments_above_shape = [&](const Json& shape) -> const auto& {
        static const std::set<std::string, std::less<>> kNone;
        const std::string* drawn = string_of(shape.get("kind"));
        const auto named = drawn ? kind_named.find(*drawn) : kind_named.end();
        if (named == kind_named.end()) {
            return kNone;
        }
        const auto [at, added] = compartments_from.try_emplace(named->second);
        if (added) {
            for (const Json* parent : kinds_above(shape)) {
                const Json* theirs = parent->get("compartments");
                if (!theirs || !theirs->is_array()) {
                    continue;
                }
                for (const Json& e : theirs->as_array()) {
                    if (const std::string* n = compartment_entry_name(e)) {
                        at->second.insert(*n);
                    }
                }
            }
        }
        return at->second;
    };
    for (const auto& [id, s] : members(shapes)) {
        const std::string path = "shapes." + id;
        if (!kShapeId.test(id)) {
            error("Shape name \"" + id + "\" is not an identifier", path);
        }
        if (!js_truthy(&s) || !(s.is_object() || s.is_array())) {
            error("A shape is an object", path);
        } else if (!js_truthy(s.get("svg")) && !js_truthy(s.get("base"))) {
            warn("Shape has neither svg nor base; it draws as a box", path);
        }
        // A shape that draws a kind is a kind too, with the facts it declares and those of the
        // kind it draws (element_fact_specs): its facts are checked as a kind's are.
        const Json* facts = s.is_object() ? s.get("facts") : nullptr;
        if (!facts || facts->is_null()) {
            continue;
        }
        check_facts(facts, path);
        // The shape is a kind when it says which kind it draws and no kind has its name: a kind
        // of the name is what a reference means (LibrarySet::kind_base). Nothing reads the facts
        // of a shape that is no kind, which the author is told once the shape declares any.
        const bool declares = !members(facts).empty();
        if (const auto same = kind_named.find(id);
            same != kind_named.end() && same->second->is_object()) {
            if (declares) {
                warn("A kind has this shape's name, and the name means the kind, so the "
                     "shape's facts are not read: declare them on the kind",
                    path + ".facts");
            }
            continue;
        }
        if (!js_truthy(s.get("kind"))) {
            if (declares) {
                warn("A shape with facts needs a kind: without one no element is declared with "
                     "the shape",
                    path + ".facts");
            }
            continue;
        }
        // `name "text"` is a compartment's line or a text fact, never both: as for a kind below.
        const auto& compartments_above = compartments_above_shape(s);
        for (const auto& [fact, _] : members(facts)) {
            if (compartments_above.contains(fact)) {
                error("\"" + fact
                        + "\" is a compartment of the kind it draws, so it cannot name a fact too",
                    path + ".facts." + fact);
            }
        }
    }
    static const std::set<std::string, std::less<>> kThemeKeys(
        theme_keys().begin(), theme_keys().end());
    for (const auto& [id, t] : members(m.get("themes"))) {
        std::string path = "themes." + id;
        if (!kShapeId.test(id)) {
            error("Theme name \"" + id + "\" is not an identifier", path);
        }
        if (!t.is_object()) {
            error("A theme is an object", path);
            continue;
        }
        for (const auto& [k, v] : t.as_object()) {
            if (k == "extends" || k == "label" || k == "description") {
                continue;
            }
            if (k == "nodes" || k == "edge" || k == "edgeText") {
                error(k == "nodes" ? "A theme's look for a kind is a rule: write \"rules\": [{ "
                                     "\"kind\": …, \"style\": { … } }]"
                                   : "A theme colours lines with a rule: write \"rules\": [{ "
                                     "\"target\": \"relationships\", "
                                     "\"style\": { \""
                            + std::string(k == "edge" ? "stroke" : "fontColor") + "\": … } }]",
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
                    if (target
                        && !(target->is_string()
                            && (target->as_string() == "elements"
                                || target->as_string() == "relationships"))) {
                        error(
                            "A rule's target is \"elements\" or \"relationships\"", at + ".target");
                    }
                    const bool for_lines
                        = target && target->is_string() && target->as_string() == "relationships";
                    for (const char* key : { "kind", "tag" }) {
                        if (const Json* value = rule.get(key); value && !value->is_string()) {
                            error(std::string("A rule's ") + key + " is a string", at + "." + key);
                        }
                    }
                    // A kind without a colon is built in or the library's own; `alias:kind` is a
                    // dependency's, which is checked where the library is used.
                    if (const std::string* kind = string_of(rule.get("kind"));
                        kind && kind->find(':') == std::string::npos) {
                        std::vector<std::string> known;
                        if (for_lines) {
                            known.emplace_back(kAsyncKind);
                            for (const auto& [line, _] : members(m.get("relationships"))) {
                                known.push_back(line);
                            }
                        } else {
                            known = builtin_kinds();
                            known.emplace_back(kNoteBase); // the base of comments
                            for (const auto& [own_kind, _] : members(m.get("kinds"))) {
                                known.push_back(own_kind);
                            }
                            for (const auto& [shape_id, shape] : members(shapes)) {
                                if (shape.is_object() && string_of(shape.get("kind"))) {
                                    known.push_back(shape_id);
                                }
                            }
                        }
                        if (std::find(known.begin(), known.end(), *kind) == known.end()) {
                            auto near = closest(*kind, known);
                            warn(std::string("No ") + (for_lines ? "relationship kind" : "kind")
                                    + " \"" + *kind + "\" in this library or built in"
                                    + (near ? "; did you mean " + *near + "?" : "")
                                    + dotted_ref_hint(*kind),
                                at + ".kind");
                        }
                    }
                    const Json* style = rule.get("style");
                    if (style && style->is_object() && style->get("shape")) {
                        error("A theme colours what a document draws and cannot set a shape",
                            at + ".style.shape");
                    } else {
                        check_style(style, at, for_lines ? kLineKeys : kElementKeys, "A rule's",
                            for_lines ? "relationship" : "element");
                    }
                    for (const auto& [key, _] : rule.as_object()) {
                        if (key != "target" && key != "kind" && key != "tag" && key != "style") {
                            warn("Unknown rule key \"" + key + "\"", at + "." + key);
                        }
                    }
                }
                continue;
            }
            if (!kThemeKeys.count(k)) {
                warn("Unknown theme key \"" + k + "\"", path + "." + k);
            }
        }
    }
    const Json* dependencies = m.get("dependencies");
    for (const auto& [id, c] : members(composites)) {
        if (!kShapeId.test(id)) {
            error("Composite name \"" + id + "\" is not an identifier", "composites." + id);
        }
        if (js_truthy(shapes ? shapes->get(id) : nullptr)) {
            error("\"" + id + "\" is both a shape and a composite", "composites." + id);
        }
        if (!(js_number(c.get("width")) > 0) || !(js_number(c.get("height")) > 0)) {
            error("A composite needs a width and height", "composites." + id);
        }
        const Json* parts = c.get("parts");
        if (parts && parts->is_array()) {
            for (std::size_t i = 0; i < parts->as_array().size(); ++i) {
                const Json& part = parts->as_array()[i];
                std::string shape = js_string(part.get("shape"));
                bool local = shape.find(':') == std::string::npos;
                std::string path = "composites." + id + ".parts." + std::to_string(i);
                if (local && !js_truthy(shapes ? shapes->get(shape) : nullptr)) {
                    error("Part \"" + shape + "\" is not a shape of this library"
                            + dotted_ref_hint(shape),
                        path);
                }
                std::string alias = shape.substr(0, shape.find(':'));
                bool known = false;
                for (const auto& [dep, _] : members(dependencies)) {
                    known = known || default_library_alias(dep) == alias;
                }
                if (!local && !known) {
                    warn("Part \"" + shape + "\" refers to a library that is not a dependency",
                        path);
                }
            }
        }
    }
    // The first answer `look(entry, id)` gives, from the kind `kind_id` of this manifest up the
    // library's kinds it is built on (nullopt to go on up); false when none answers.
    auto nearest_up = [&](const std::string& kind_id, const auto& look) {
        std::set<std::string, std::less<>> seen;
        for (std::string at = kind_id; kinds && seen.insert(at).second;) {
            const Json* k = kinds->get(at);
            if (!k || !k->is_object()) {
                return false;
            }
            if (std::optional<bool> answer = look(*k, at)) {
                return *answer;
            }
            const std::string* base = string_of(k->get("kind"));
            if (!base) {
                return false;
            }
            at = *base;
        }
        return false;
    };
    // Whether the kind draws its label: its own `kindLabel`, else the nearest, as LibrarySet::kind
    // reads it.
    auto draws_kind_label = [&](const std::string& kind_id) {
        return nearest_up(kind_id, [](const Json& k, const std::string&) -> std::optional<bool> {
            if (const Json* v = k.get("kindLabel"); v && v->is_bool()) {
                return v->as_bool();
            }
            return std::nullopt;
        });
    };
    // The same in notation `n`, whose drawing of each kind on the way up is laid over it
    // (LibrarySet::kind_entry), so a drawing's kindLabel wins over the kind's own.
    auto draws_kind_label_in = [&](const Json& n, const std::string& kind_id) {
        const Json* drawings = n.get("kinds");
        return nearest_up(
            kind_id, [&](const Json& k, const std::string& at) -> std::optional<bool> {
                const Json* drawing
                    = drawings && drawings->is_object() ? drawings->get(at) : nullptr;
                if (const Json* v
                    = drawing && drawing->is_object() ? drawing->get("kindLabel") : nullptr;
                    v && v->is_bool()) {
                    return v->as_bool();
                }
                if (const Json* v = k.get("kindLabel"); v && v->is_bool()) {
                    return v->as_bool();
                }
                return std::nullopt;
            });
    };
    // Whether the kind, or a kind it is built on, declares the fact.
    auto declares_fact = [&](const std::string& kind_id, std::string_view fact) {
        return nearest_up(kind_id, [&](const Json& k, const std::string&) -> std::optional<bool> {
            const Json* facts = k.get("facts");
            if (facts && facts->is_object() && facts->get(fact)) {
                return true;
            }
            return std::nullopt;
        });
    };
    // Whether the kind, or a kind it is built on, has compartments.
    auto has_compartments = [&](const std::string& kind_id) {
        return nearest_up(kind_id, [](const Json& k, const std::string&) -> std::optional<bool> {
            if (const Json* v = k.get("compartments");
                v && v->is_array() && !v->as_array().empty()) {
                return true;
            }
            return std::nullopt;
        });
    };
    // Whether the kind shows a stereotype: its own, else its base's (one step, as the renderer
    // reads it).
    auto has_stereotype = [&](const std::string& kind_id) {
        auto own = [&](const Json* k) {
            const std::string* v = k && k->is_object() ? string_of(k->get("stereotype")) : nullptr;
            return v && !v->empty();
        };
        const Json* k = kinds ? kinds->get(kind_id) : nullptr;
        if (own(k)) {
            return true;
        }
        const std::string* base = k && k->is_object() ? string_of(k->get("kind")) : nullptr;
        return base && *base != kind_id && own(kinds->get(*base));
    };
    // What the label line of the kind `kind_id`, which draws its label, takes the place of,
    // reported at `path` (the kind's, or a notation's drawing of it that turns the label on).
    auto check_label_line = [&](const std::string& kind_id, const std::string& path,
                                bool in_notation) {
        auto at = [&](const char* key) { return in_notation ? path : path + "." + key; };
        const Json* own = kinds ? kinds->get(kind_id) : nullptr;
        // A label is a kind's own (LibrarySet::kind falls back to its id); an abstract kind is not
        // drawn.
        const Json* abstract = own ? own->get("abstract") : nullptr;
        if (!(abstract && abstract->is_bool() && abstract->as_bool())
            && !(own && js_truthy(own->get("label")))) {
            warn("A kind that draws its label needs a label; without one its id is drawn, "
                 "capitalised",
                at("label"));
        }
        if (has_stereotype(kind_id)) {
            warn("A kind that draws its label shows no stereotype beside a written name: the label "
                 "takes its place",
                at("stereotype"));
        }
        if (has_compartments(kind_id)) {
            warn(
                "A kind that draws its label does not draw it on an element with compartment lines",
                at("compartments"));
        }
    };
    // A kind's drawing keys, in a kind (`whole` is the kind) or in a notation's drawing of it
    // (`whole` is the kind with the drawing laid over it, which the checks that need the whole kind
    // read).
    auto check_kind = [&](const Json& k, const Json& whole, const std::string& id,
                          const std::string& path, bool in_notation) {
        for (const char* key : { "label", "description", "category", "shape", "base", "kind",
                 "fill", "stroke", "fontColor", "stereotype" }) {
            if (const Json* v = k.get(key);
                v && !v->is_null() && !v->is_string() && !(in_notation && kinds_own(key))) {
                error(std::string(key) + " must be a string", path + "." + key);
            }
        }
        if (!in_notation) {
            // The kind it is built on: a built-in kind or another of this library's, as a shape
            // names the kind it draws.
            if (const std::string* built_on = string_of(k.get("kind"));
                built_on && !built_on->empty()) {
                const Json* own = kinds ? kinds->get(*built_on) : nullptr;
                if (*built_on == id) {
                    error("A kind cannot be built on itself", path + ".kind");
                } else if (!js_truthy(own) && !kind_shape(*built_on)) {
                    error("Kind \"" + *built_on
                            + "\" is neither a built-in kind nor a kind of this library",
                        path + ".kind");
                } else {
                    // Up the library's own kinds: one that comes back here is a cycle.
                    // One among them that leaves this kind out is reported on those in it.
                    std::unordered_set<const Json*> seen;
                    for (const Json* at = own; at && at->is_object() && seen.insert(at).second;) {
                        const std::string* up = string_of(at->get("kind"));
                        if (!up || up->empty()) {
                            break;
                        }
                        if (*up == id) {
                            error("Kind \"" + id + "\" is built on itself through \"" + *built_on
                                    + "\"",
                                path + ".kind");
                            break;
                        }
                        at = kinds->get(*up);
                    }
                }
            }
        }
        if (const std::string* shape = string_of(k.get("shape"))) {
            if (shape->find(':') == std::string::npos) {
                if (!js_truthy(shapes ? shapes->get(*shape) : nullptr)
                    && !js_truthy(composites ? composites->get(*shape) : nullptr)) {
                    error("Shape \"" + *shape + "\" is not a shape or composite of this library"
                            + dotted_ref_hint(*shape),
                        path + ".shape");
                }
            } else {
                std::string alias = shape->substr(0, shape->find(':'));
                bool known = false;
                for (const auto& [dep, _] : members(dependencies)) {
                    known = known || default_library_alias(dep) == alias;
                }
                if (!known) {
                    warn("Shape \"" + *shape + "\" refers to a library that is not a dependency",
                        path + ".shape");
                }
            }
        } else if (!in_notation && !js_truthy(k.get("base")) && !js_truthy(k.get("kind"))) {
            warn("Kind has neither shape nor base; its elements draw as boxes", path);
        }
        for (const char* key : { "width", "height" }) {
            if (const Json* v = k.get(key);
                v && !v->is_null() && !(v->is_number() && v->as_number() > 0)) {
                error(std::string(key) + " must be a positive number", path + "." + key);
            }
        }
        if (js_truthy(k.get("width")) != js_truthy(k.get("height"))) {
            error("width and height go together", path);
        }
        // Outside a notation, the last three are reported as a notation's drawing below.
        static constexpr std::array<std::string_view, 7> kFlags { "hideName", "kindLabel", "closed",
            "canContain", "attached", "hidden", "listed" };
        for (std::string_view key : std::span(kFlags).first(in_notation ? 7 : 4)) {
            if (const Json* v = k.get(key);
                v && !v->is_null() && !v->is_bool() && !(in_notation && kinds_own(key))) {
                error(std::string(key) + " must be true or false", path + "." + std::string(key));
            }
        }
        // A port holds nothing, whatever its kind says.
        if (const Json* v = k.get("canContain");
            !in_notation && v && v->is_bool() && v->as_bool()) {
            const bool port
                = nearest_up(id, [&](const Json& entry, const std::string&) -> std::optional<bool> {
                      const std::string* up = string_of(entry.get("kind"));
                      return up && *up == kPortKind ? std::optional(true) : std::nullopt;
                  });
            if (port) {
                warn("A port holds nothing: canContain has no effect on a kind of port",
                    path + ".canContain");
            }
        }
        // A kind that draws its label: what the label line takes the place of. (A notation that
        // turns it on is checked with the notations.)
        if (!in_notation && draws_kind_label(id)) {
            check_label_line(id, path, false);
        }
        // Where a notation draws the kind's elements: the library's own drawing is the model's.
        if (!in_notation) {
            for (const char* key : { "attached", "hidden", "listed", "keyArea" }) {
                if (const Json* v = k.get(key); v && !v->is_null()) {
                    error("`" + std::string(key)
                            + "` is a notation's drawing: set it under notations.<name>.kinds."
                            + id,
                        path + "." + key);
                }
            }
        }
        // The rows that come first in a table, above a line: a fact its rows' kind declares.
        if (const Json* v = k.get("keyArea"); in_notation && v && !v->is_null()) {
            if (!v->is_string() || v->as_string().empty()) {
                error("keyArea is the fact whose rows go above the key line", path + ".keyArea");
            } else {
                if (const std::string* base = string_of(whole.get("base"));
                    !base || *base != "table") {
                    warn("Only a kind on the base shape table draws a key area", path + ".keyArea");
                }
                bool declared = false;
                for (const auto& [_, other] : members(m.get("kinds"))) {
                    const Json* facts = other.is_object() ? other.get("facts") : nullptr;
                    declared
                        = declared || (facts && facts->is_object() && facts->get(v->as_string()));
                }
                if (!declared) {
                    warn("No kind of this library declares the fact \"" + v->as_string() + "\"",
                        path + ".keyArea");
                }
            }
        }
        check_fact_looks(k, whole, path, kElementKeys, "element");
        // A table's rows are elements inside it, and a row is one line of it: neither draws a
        // compartment. For a notation, when it is the notation that draws the kind as one.
        if (const Json* list = whole.get("compartments");
            list && list->is_array() && !list->as_array().empty()) {
            if (const std::string* base = string_of(whole.get("base"));
                base && (*base == "table" || *base == "row") && (!in_notation || k.get("base"))) {
                warn("A kind drawn as a " + *base
                        + " takes no compartment lines: " + table_parts(*base),
                    path + (in_notation ? ".base" : ".compartments"));
            }
        }
        // What a row of the kind shows for a fact: `"marks": { "key": { "text": "PK" } }`.
        if (const Json* marks = k.get("marks"); marks && !marks->is_null()) {
            if (!marks->is_object()) {
                error("marks must be an object of facts", path + ".marks");
            }
            // An empty one clears the kind's marks (a notation that draws no row).
            else if (const std::string* base = string_of(whole.get("base"));
                !marks->as_object().empty() && (!base || *base != "row")) {
                warn("Only a kind on the base shape row draws marks", path + ".marks");
            }
            for (const auto& [fact, mark] : members(marks)) {
                const std::string at = path + ".marks." + fact;
                if (!mark.is_object()) {
                    error("A mark is an object, with the text to show", at);
                    continue;
                }
                if (const Json* text = mark.get("text");
                    text && !text->is_null() && !text->is_string()) {
                    error("A mark's text must be a string", at + ".text");
                }
                for (const auto& [key, _] : members(&mark)) {
                    if (key != "text") {
                        warn("Unknown mark key \"" + key + "\"", at + "." + key);
                    }
                }
                check_fact_name(whole, fact, at);
            }
        }
        if (const Json* v = k.get("abstract");
            !in_notation && v && !v->is_null() && !v->is_bool()) {
            error("abstract must be true or false", path + ".abstract");
        }
        if (const Json* v = k.get("on"); !in_notation && v && !v->is_null() && !v->is_bool()) {
            error("on must be true or false: whether its elements sit on another element",
                path + ".on");
        }
        if (const Json* d = k.get("drawing"); d && !d->is_null()) {
            if (!d->is_object()) {
                error(
                    "A kind's drawing is an object of width, height, labelPosition, row and layers",
                    path + ".drawing");
            } else {
                for (const char* key : { "width", "height" }) {
                    if (const Json* v = d->get(key);
                        !v || !(v->is_number() && v->as_number() > 0)) {
                        error(std::string("A drawing's ") + key + " is a positive number",
                            path + ".drawing." + key);
                    }
                }
                const Json* layers = d->get("layers");
                if (!layers || !layers->is_array()) {
                    error("A drawing's layers are an array of parts", path + ".drawing.layers");
                } else {
                    for (std::size_t i = 0; i < layers->as_array().size(); ++i) {
                        const Json& l = layers->as_array()[i];
                        const std::string at = path + ".drawing.layers." + std::to_string(i);
                        const std::string* part
                            = l.is_object() ? string_of(l.get("part")) : nullptr;
                        if (!part) {
                            error("A layer names its part", at);
                            continue;
                        }
                        // A name without a `{fact}` names one part; one with names a part per
                        // value.
                        const auto open = part->find('{');
                        if (open == std::string::npos) {
                            if (!js_truthy(m.get("parts") ? m.get("parts")->get(*part) : nullptr)) {
                                error("Part \"" + *part + "\" is not a part of this library",
                                    at + ".part");
                            }
                        } else {
                            const auto close = part->find('}', open);
                            if (close == std::string::npos || close == open + 1
                                || part->find('{', open + 1) != std::string::npos) {
                                error("A part's name holds one {fact}: \"marker_{trigger}\"",
                                    at + ".part");
                            } else if (std::string fact = part->substr(open + 1, close - open - 1);
                                !declares_fact(id, fact)) {
                                error("\"" + fact
                                        + "\" is not a fact of this kind or of the kinds it is "
                                          "built on",
                                    at + ".part");
                            }
                        }
                        for (const auto& [fact, values] : members(l.get("if"))) {
                            if (!declares_fact(id, fact)) {
                                error("\"" + fact
                                        + "\" is not a fact of this kind or of the kinds it is "
                                          "built on",
                                    at + ".if." + fact);
                            }
                            const bool ok = values.is_string()
                                || (values.is_array()
                                    && std::ranges::all_of(values.as_array(),
                                        [](const Json& v) { return v.is_string(); }));
                            if (!ok) {
                                error("A layer's if is a value or a list of values",
                                    at + ".if." + fact);
                            }
                        }
                        for (const auto& [key, value] : members(l.get("unlessStyle"))) {
                            if (!kElementKeys.contains(key)) {
                                error("Unknown element style key \"" + key + "\"",
                                    at + ".unlessStyle." + key);
                            }
                            // As a kind's `style` writes it: an on/off key is "1" or "0".
                            if (!value.is_string()) {
                                error("A style value is a string", at + ".unlessStyle." + key);
                            } else if (boolean_style_key(key) && value.as_string() != "0"
                                && value.as_string() != "1") {
                                error("\"" + key
                                        + "\" is on or off: write \"1\" or \"0\", as in a kind's "
                                          "style",
                                    at + ".unlessStyle." + key);
                            }
                        }
                    }
                }
            }
        }
        if (const Json* owns = k.get("owns"); !in_notation && owns && !owns->is_null()) {
            if (!owns->is_array()) {
                error("owns must be a list of this library's kinds", path + ".owns");
            } else {
                for (const Json& o : owns->as_array()) {
                    if (!o.is_string() || !js_truthy(m.get("kinds")->get(o.as_string()))) {
                        error("owns names \"" + js_string(&o)
                                + "\", which is not a kind of this library",
                            path + ".owns");
                    }
                }
            }
        }
        check_style(k.get("style"), path, kElementKeys, "A kind's", "element");
    };
    for (const auto& [id, k] : members(m.get("kinds"))) {
        std::string path = "kinds." + id;
        if (!kShapeId.test(id)) {
            error("Kind name \"" + id + "\" is not an identifier", path);
        }
        if (!js_truthy(&k) || !k.is_object()) {
            error("A kind is an object", path);
            continue;
        }
        check_kind(k, k, id, path, false);
        check_facts(k.get("facts"), path);
        // The kinds it is built on, the nearest first: a kind built on itself is an error reported
        // above.
        const std::vector<const Json*> bases = kinds_above(k);
        // `name "text"` is a compartment's line or a text fact by what the kind declares, with the
        // kinds it is built on: never both. Reported on the kind that declares the second of the
        // two.
        {
            std::set<std::string, std::less<>> facts_above, compartments_above;
            for (const Json* parent : bases) {
                for (const auto& [fact, _] : members(parent->get("facts"))) {
                    facts_above.insert(fact);
                }
                if (const Json* theirs = parent->get("compartments");
                    theirs && theirs->is_array()) {
                    for (const Json& e : theirs->as_array()) {
                        if (const std::string* n = compartment_entry_name(e)) {
                            compartments_above.insert(*n);
                        }
                    }
                }
            }
            const Json* facts = k.get("facts");
            if (const Json* list = k.get("compartments"); list && list->is_array()) {
                for (std::size_t i = 0; i < list->as_array().size(); ++i) {
                    if (const std::string* word = compartment_entry_name(list->as_array()[i]); word
                        && ((facts && facts->is_object() && facts->get(*word))
                            || facts_above.contains(*word))) {
                        error("\"" + *word
                                + "\" is a fact of the kind, so it cannot name a compartment too",
                            path + ".compartments." + std::to_string(i));
                    }
                }
            }
            for (const auto& [fact, _] : members(facts)) {
                if (compartments_above.contains(fact)) {
                    error("\"" + fact
                            + "\" is a compartment of the kind it is built on, so it cannot name a "
                              "fact too",
                        path + ".facts." + fact);
                }
            }
        }
        // Its compartments against those of the kinds it is built on, as the lowering checks a
        // document's kind (check_declared_compartments).
        bool corner_above = false; // whether one of theirs is in the corner
        if (const Json* list = k.get("compartments"); list && list->is_array()) {
            const std::string* base = string_of(k.get("kind"));
            const std::vector<KindCompartment> inherited = manifest_compartments(bases);
            std::unordered_map<std::string_view, const KindCompartment*> by_name;
            const KindCompartment* corner = nullptr;
            for (const KindCompartment& c : inherited) {
                by_name.emplace(c.name, &c);
                if (!corner && c.corner) {
                    corner = &c;
                }
            }
            corner_above = corner != nullptr;
            for (std::size_t i = 0; i < list->as_array().size(); ++i) {
                const auto c = manifest_compartment(list->as_array()[i]);
                if (!c) {
                    continue; // an error below
                }
                const std::string where = path + ".compartments." + std::to_string(i);
                const std::string named = "Compartment \"" + c->name + "\"";
                const auto found = by_name.find(c->name);
                const KindCompartment* had = found == by_name.end() ? nullptr : found->second;
                if (had && base && !c->has_options()) {
                    warn(
                        named + " is already declared by \"" + *base + "\"; remove it here", where);
                }
                if (c->corner && corner && corner->name != c->name) {
                    error("Only one compartment goes in the corner, and \"" + corner->name
                            + "\" of a kind it is built on is there; remove the placement here",
                        where + ".placement");
                    continue;
                }
                // What the corner does not draw: what this entry says, or what it moves there.
                const bool there = had && had->corner;
                if (!c->corner && !there) {
                    continue;
                }
                const bool had_title = had && !there && had->title;
                const bool had_keep = had && !there && had->keep_empty;
                const bool title = c->title ? !c->title->empty() : had_title;
                const bool keep = c->keep_empty.value_or(had_keep);
                if (!title && !keep) {
                    continue;
                }
                // Taken away where the base gives it, and not written otherwise.
                std::vector<std::string> fix;
                if (title) {
                    fix.push_back(had_title ? "set title to \"\"" : "remove title");
                }
                if (keep) {
                    fix.push_back(had_keep ? "set keepEmpty to false" : "remove keepEmpty");
                }
                warn(named + " is drawn in the corner, which shows its lines alone, without "
                        + (title && keep ? "a title or keepEmpty"
                                : title  ? "a title"
                                         : "keepEmpty")
                        + ": " + fix.front() + (fix.size() > 1 ? " and " + fix.back() : ""),
                    where);
            }
        }
        if (const Json* list = k.get("compartments"); list && !list->is_null()) {
            if (!list->is_array()) {
                error("compartments must be a list", path + ".compartments");
                continue;
            }
            std::set<std::string, std::less<>> names;
            bool corner = false; // a second one is reported above where a base has one there
            for (std::size_t i = 0; i < list->as_array().size(); ++i) {
                const Json& entry = list->as_array()[i];
                const std::string at = path + ".compartments." + std::to_string(i);
                const std::string* compartment = compartment_entry_name(entry);
                if (!compartment) {
                    error("A compartment is a name or an object with a name", at);
                    continue;
                }
                if (kElementKeys.contains(*compartment)) {
                    error(
                        "\"" + *compartment + "\" is a style key, so it cannot name a compartment",
                        at);
                } else if (!is_compartment_name(*compartment)) {
                    error("\"" + *compartment
                            + "\" cannot name a compartment: it is not an identifier, or it is a "
                              "word of the language",
                        at);
                } else if (!names.insert(*compartment).second) {
                    error("Compartment \"" + *compartment + "\" is listed twice", at);
                }
                if (!entry.is_object()) {
                    continue;
                }
                if (const Json* v = entry.get("title"); v && !v->is_null() && !v->is_string()) {
                    error("title must be a string", at + ".title");
                }
                if (const Json* v = entry.get("keepEmpty"); v && !v->is_null() && !v->is_bool()) {
                    error("keepEmpty must be true or false", at + ".keepEmpty");
                }
                if (const Json* v = entry.get("placement"); v && !v->is_null()) {
                    if (!(v->is_string() && v->as_string() == "corner")) {
                        error("placement must be \"corner\", or left out for a compartment under "
                              "the name",
                            at + ".placement");
                    } else if (!corner_above && std::exchange(corner, true)) {
                        error("Only one compartment goes in the corner", at + ".placement");
                    }
                }
            }
        }
    }
    // What each end's multiplicity draws: an object of `arrow`, `fill` and `text`
    // (`{ "arrow": "oval", "text": "P" }`). `endArrows` at both ends, `sourceArrows` at the source
    // end over them.
    auto check_end_arrows = [&](const Json& r, const std::string& path) {
        for (const char* group : { "endArrows", "sourceArrows" }) {
            const Json* arrows = r.get(group);
            if (!arrows || arrows->is_null()) {
                continue;
            }
            const std::string at = path + "." + group;
            if (!arrows->is_object()) {
                error(std::string(group) + " must be an object of multiplicities", at);
            }
            for (const auto& [multiplicity, arrow] : members(arrows)) {
                if (arrow.is_string()) {
                    error("An end arrow is an object: { \"arrow\": \"" + arrow.as_string() + "\" }",
                        at + "." + multiplicity);
                    continue;
                }
                if (!arrow.is_object()) {
                    error("An end arrow is an object of arrow, fill and text",
                        at + "." + multiplicity);
                    continue;
                }
                if (!arrow.get("arrow") && !arrow.get("text")) {
                    warn("An end arrow without arrow or text changes nothing",
                        at + "." + multiplicity);
                }
                if (arrow.get("fill") && !arrow.get("arrow")) {
                    error("fill goes with an arrow", at + "." + multiplicity + ".fill");
                }
                for (const auto& [key, v] : arrow.as_object()) {
                    const std::string in = at + "." + multiplicity + "." + key;
                    if (key == "arrow" || key == "text") {
                        if (!v.is_string() || (key == "arrow" && v.as_string().empty())) {
                            error(key == "arrow" ? "arrow is the name of an arrowhead"
                                                 : "text must be a string",
                                in);
                        }
                    } else if (key == "fill") {
                        if (!v.is_bool()) {
                            error("fill must be true or false", in);
                        }
                    } else {
                        warn("Unknown end arrow key \"" + key
                                + "\" (an end arrow has arrow, fill and text)",
                            in);
                    }
                }
            }
        }
    };
    // The compartments the library's kinds declare, for the `row` of a notation's line.
    std::set<std::string, std::less<>> compartment_names;
    for (const auto& [_, kind] : members(m.get("kinds"))) {
        const Json* list = kind.is_object() ? kind.get("compartments") : nullptr;
        if (list && list->is_array()) {
            for (const Json& entry : list->as_array()) {
                if (const std::string* declared = compartment_entry_name(entry)) {
                    compartment_names.insert(*declared);
                }
            }
        }
    }
    // The keys a relationship kind's drawing takes besides its style and fact looks, in the kind or
    // in a notation's drawing of it: Chen's participation, a line drawn as a node or a nested
    // source.
    auto check_line_drawing = [&](const Json& r, const std::string& path) {
        for (const char* key : { "participation", "nest" }) {
            if (const Json* v = r.get(key); v && !v->is_null() && !v->is_bool()) {
                error(std::string(key) + " must be true or false", path + "." + key);
            }
        }
        if (const Json* node = r.get("node"); node && !node->is_null()) {
            const std::string* kind = string_of(node);
            const Json* library_kinds = m.get("kinds");
            if (!kind
                || !js_truthy(library_kinds && library_kinds->is_object()
                        ? library_kinds->get(*kind)
                        : nullptr)) {
                std::string names;
                for (const auto& [kind_name, _] : members(library_kinds)) {
                    names += (names.empty() ? "" : ", ") + kind_name;
                }
                error(
                    "node is a kind of this library, whose drawing in the notation the line takes ("
                        + names + "); its look goes under the notation's kinds",
                    path + ".node");
            }
        }
    };
    for (const auto& [id, r] : members(m.get("relationships"))) {
        std::string path = "relationships." + id;
        if (!kShapeId.test(id)) {
            error("Relationship kind name \"" + id + "\" is not an identifier", path);
        }
        if (!r.is_object()) {
            error("A relationship kind is an object", path);
            continue;
        }
        for (const char* key : { "label", "description", "twoWay" }) {
            if (const Json* v = r.get(key); v && !v->is_null() && !v->is_string()) {
                error(std::string(key) + " must be a string", path + "." + key);
            }
        }
        // `twoWay` is a fact clause of this kind: `towards both`.
        if (const std::string* two = string_of(r.get("twoWay"))) {
            const auto space = two->find(' ');
            const std::string fact = two->substr(0, space);
            const std::string value
                = space == std::string::npos ? std::string() : two->substr(space + 1);
            const Json* facts = r.get("facts");
            const Json* spec = facts && facts->is_object() ? facts->get(fact) : nullptr;
            const Json* values = spec ? spec->get("values") : nullptr;
            const bool ok = values && values->is_array()
                && std::ranges::any_of(values->as_array(),
                    [&](const Json& v) { return v.is_string() && v.as_string() == value; });
            if (!ok) {
                error("twoWay is a fact of this relationship kind and one of its values: \"towards "
                      "both\"",
                    path + ".twoWay");
            }
        }
        check_style(r.get("style"), path, kLineKeys, "A relationship kind's", "relationship");
        // The arrowhead each end's multiplicity draws (`"endArrows": { "1..*": { "arrow":
        // "ERoneToMany" } }`), and the look a fact gives the line when it holds (`"factStyles": {
        // "identifying": { … } }`).
        check_end_arrows(r, path);
        // The end that counts the relationship an entity takes part in (`"participationEnd":
        // "target"`).
        if (const Json* end = r.get("participationEnd"); end && !end->is_null()
            && (!end->is_string()
                || (end->as_string() != "source" && end->as_string() != "target"))) {
            error("participationEnd is \"source\" or \"target\"", path + ".participationEnd");
        }
        check_fact_looks(r, r, path, kLineKeys, "relationship");
        // The compartment of its source that may name its target too.
        if (const Json* row = r.get("row"); row && !row->is_null()) {
            const std::string* compartment = string_of(row);
            if (!compartment || !compartment_names.contains(*compartment)) {
                error("row names the compartment of its source that can name its target, which a "
                      "kind of this library must declare",
                    path + ".row");
            }
        }
        for (const char* key : { "participation", "node", "nest" }) {
            if (const Json* v = r.get(key); v && !v->is_null()) {
                error("`" + std::string(key)
                        + "` is a notation's drawing: set it under notations.<name>.relationships."
                        + id,
                    path + "." + key);
            }
        }
        // A fact its target is drawn as stating when the line's fact holds
        // (`"targetFacts": { "identifying": "weak" }`).
        if (const Json* facts = r.get("targetFacts"); facts && !facts->is_null()) {
            if (!facts->is_object()) {
                error("targetFacts is an object: the line's fact, then the target's",
                    path + ".targetFacts");
            }
            for (const auto& [fact, target] : members(facts)) {
                const std::string at = path + ".targetFacts." + fact;
                if (!target.is_string() || target.as_string().empty()) {
                    error("The target's fact is a name", at);
                }
                check_fact_name(r, fact, at);
            }
        }
        // What a line drawn on the canvas between kinds of elements becomes:
        // `"connects": [{ "source": ["entity"], "target": ["relationship"] }]`.
        if (const Json* connects = r.get("connects"); connects && !connects->is_null()) {
            if (!connects->is_array()) {
                error("connects is a list of pairs of kinds, each with a source, a target or both",
                    path + ".connects");
            } else {
                for (std::size_t i = 0; i < connects->as_array().size(); ++i) {
                    const Json& pair = connects->as_array()[i];
                    const std::string at = path + ".connects[" + std::to_string(i) + "]";
                    if (!pair.is_object()) {
                        error(
                            "A pair of connects is an object with a source, a target or both", at);
                        continue;
                    }
                    bool sided = false;
                    for (const auto& [side, list] : members(&pair)) {
                        if (side != "source" && side != "target") {
                            warn("Unknown connects key \"" + side + "\"", at + "." + side);
                            continue;
                        }
                        if (!list.is_array() || list.as_array().empty()) {
                            error("A side of connects is a list of this library's kinds or "
                                  "built-in kinds",
                                at + "." + side);
                            continue;
                        }
                        sided = true;
                        for (const auto& kind : list.as_array()) {
                            // A kind of this library, or a built-in one (`port`) that it has no
                            // kind of the same name for.
                            if (!kind.is_string()
                                || (!library_has_kind(kinds, kind.as_string())
                                    && !kind_shape(kind.as_string()))) {
                                error(
                                    "connects names a kind of this library or a built-in kind, not "
                                        + (kind.is_string() ? "\"" + kind.as_string() + "\""
                                                            : std::string("a value like this")),
                                    at + "." + side);
                            }
                        }
                    }
                    if (!sided) {
                        error("A pair of connects has a source, a target or both", at);
                    }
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
                        error("An end is source or target, not \"" + side + "\"",
                            path + ".ends." + side);
                        continue;
                    }
                    if (auto read = relationship_end_from_json(end); !read) {
                        error(read.error().message, path + ".ends." + side);
                    } else {
                        for (const auto& [key, _] : members(&end)) {
                            if (key != "role" && key != "multiplicity" && key != "navigable"
                                && key != "aggregation" && key != "owned" && key != "qualifiers") {
                                warn("Unknown end fact \"" + key + "\"",
                                    path + ".ends." + side + "." + key);
                            }
                        }
                    }
                }
            }
        }
        check_facts(r.get("facts"), path);
    }
    if (const Json* plain = m.get("plainRelationship"); plain && !plain->is_null()) {
        if (!plain->is_object()) {
            error("plainRelationship is an object with facts", "plainRelationship");
        } else {
            check_facts(plain->get("facts"), "plainRelationship");
        }
    }
    // A notation draws the library's own kinds and relationship kinds another way.
    if (const Json* notations = m.get("notations");
        notations && !notations->is_null() && !notations->is_object()) {
        error("notations must be an object", "notations");
    }
    std::set<std::string_view> kinds_with_row;
    for (const auto& [kind, r] : members(m.get("relationships"))) {
        if (r.is_object() && js_truthy(r.get("row"))) {
            kinds_with_row.insert(kind);
        }
    }
    for (const auto& [id, n] : members(m.get("notations"))) {
        std::string path = "notations." + id;
        if (!kShapeId.test(id)) {
            error("Notation name \"" + id + "\" is not an identifier", path);
        }
        if (!n.is_object()) {
            error("A notation is an object", path);
            continue;
        }
        // Each kind that draws its label only in this notation, whether its own drawing or one of a
        // kind it is built on turns it on.
        for (const auto& [kind_id, _] : members(kinds)) {
            if (draws_kind_label_in(n, kind_id) && !draws_kind_label(kind_id)) {
                check_label_line(kind_id, path + ".kinds." + kind_id, true);
            }
        }
        for (const char* key : { "label", "description" }) {
            if (const Json* v = n.get(key); v && !v->is_null() && !v->is_string()) {
                error(std::string(key) + " must be a string", path + "." + key);
            }
        }
        for (const auto& [key, _] : n.as_object()) {
            if (key != "label" && key != "description" && key != "kinds"
                && key != "relationships") {
                warn("Unknown notation key \"" + key
                        + "\" (a notation has label, description, kinds and relationships)",
                    path + "." + key);
            }
        }
        // A row needs both: a kind drawn as rows, and the compartment a line's row is in. A line
        // is drawn one way.
        const bool lists = std::ranges::any_of(members(n.get("kinds")), [](const auto& drawing) {
            return drawing.second.is_object() && js_truthy(drawing.second.get("listed"));
        });
        for (const auto& [kind, drawing] : members(n.get("relationships"))) {
            for (const char* other : { "node", "nest" }) {
                if (lists && drawing.is_object() && js_truthy(drawing.get(other))
                    && kinds_with_row.contains(kind)) {
                    warn("A line is drawn one way: as a row, or by " + std::string(other),
                        path + ".relationships." + kind + "." + other);
                }
            }
        }
        if (lists && kinds_with_row.empty()) {
            warn("A kind is listed, but no relationship kind has a row to list it in", path);
        }
        for (const char* group : { "kinds", "relationships" }) {
            const Json* own = m.get(group);
            if (const Json* v = n.get(group); v && !v->is_null() && !v->is_object()) {
                error(std::string(group) + " must be an object", path + "." + group);
            }
            for (const auto& [kind, entry] : members(n.get(group))) {
                std::string at = path + "." + group + "." + kind;
                const bool line = std::string_view(group) == "relationships";
                if (!js_truthy(own && own->is_object() ? own->get(kind) : nullptr)) {
                    error(std::string(line ? "Relationship kind" : "Kind") + " \"" + kind
                            + "\" is not one of this library's; a notation draws the library's own",
                        at);
                    continue;
                }
                if (!entry.is_object()) {
                    error("A notation's drawing of a kind is an object", at);
                    continue;
                }
                // The kind with the drawing laid over it, as kind() and relationship_kind() draw
                // it. Keys a notation may not set are reported, and left out of it.
                const Json whole
                    = laid_over(*own->get(kind), entry, line ? relationship_kinds_own : kinds_own);
                // A null would clear the kind's key; a drawing leaves out what it keeps. (A null
                // style value is reported by check_style.)
                for (const auto& [key, value] : entry.as_object()) {
                    if (value.is_null() && !(line ? relationship_kinds_own : kinds_own)(key)) {
                        error("A notation's `" + key
                                + "` cannot be null: leave it out to keep the kind's own",
                            at + "." + key);
                    }
                }
                if (line) {
                    for (const auto& [key, _] : entry.as_object()) {
                        if (relationship_kinds_own(key)) {
                            error("`" + key + "` belongs to the relationship kind, not a notation",
                                at + "." + key);
                        } else if (key != "style" && key != "endArrows" && key != "sourceArrows"
                            && key != "factStyles" && key != "participation" && key != "node"
                            && key != "nest") {
                            error("A notation's drawing of a relationship kind takes style, "
                                  "endArrows, sourceArrows, factStyles, "
                                  "participation, node and nest",
                                at + "." + key);
                        }
                    }
                    check_style(entry.get("style"), at, kLineKeys, "A notation's", "relationship");
                    check_end_arrows(entry, at);
                    check_fact_looks(entry, whole, at, kLineKeys, "relationship");
                    check_line_drawing(entry, at);
                } else {
                    for (std::string_view key : kKindsOwn) {
                        if (entry.get(key)) {
                            error(key == "kind" ? std::string("`kind` (what it is built on) "
                                                              "belongs to the kind, not a notation")
                                                : "`" + std::string(key)
                                        + "` belongs to the kind, not a notation",
                                at + "." + std::string(key));
                        }
                    }
                    check_kind(entry, whole, kind, at, true);
                }
            }
        }
    }
    for (const auto& [id, p] : members(m.get("parts"))) {
        if (!kShapeId.test(id)) {
            error("Part name \"" + id + "\" is not an identifier", "parts." + id);
        }
        if (!p.is_object() || !string_of(p.get("svg"))) {
            error("A part is an object with svg", "parts." + id);
        }
    }
    if (const Json* renamed = m.get("renamed"); renamed && !renamed->is_null()) {
        if (!renamed->is_object()) {
            error("renamed is an object of kinds and relationships", "renamed");
        }
        for (const char* group : { "kinds", "relationships" }) {
            for (const auto& [id, now] : members(renamed->get(group))) {
                if (!now.is_string()) {
                    error("What a renamed kind is now written as is a string",
                        std::string("renamed.") + group + "." + id);
                }
            }
        }
    }
    for (const auto& [id, f] : members(fragments)) {
        if (!kShapeId.test(id)) {
            error("Fragment name \"" + id + "\" is not an identifier", "fragments." + id);
        }
        if (!string_of(f.get("text"))) {
            error("A fragment needs text", "fragments." + id);
        }
    }
    for (const auto& [dep, range] : members(dependencies)) {
        if (!is_library_name(dep)) {
            error("Dependency \"" + dep + "\" is not a library name", "dependencies." + dep);
        }
        const std::string* r = string_of(&range);
        if (!r || !is_valid_range(*r)) {
            error("\"" + js_string(&range) + "\" is not a version range", "dependencies." + dep);
        }
    }
    return issues;
}

std::string expand_fragment(const Json& fragment,
    const std::map<std::string, std::string, std::less<>>& values, const std::string& alias)
{
    std::map<std::string, std::string, std::less<>> defaults;
    const Json* params = fragment.get("params");
    if (params && params->is_array()) {
        for (const auto& p : params->as_array()) {
            std::string name = js_string(p.get("name"));
            const Json* d = p.get("default");
            defaults[name] = d && !d->is_null() ? js_string(d) : name;
        }
    }
    static const Regex kPlaceholder("\\$\\{(\\w+)\\}", "g");
    const std::string* text = string_of(fragment.get("text"));
    return kPlaceholder.replace(
        text ? *text : std::string(),
        [&](const js::Match& m) -> std::string {
            std::string name = m.str(1);
            if (name == "alias") {
                return alias;
            }
            if (auto it = values.find(name); it != values.end()) {
                return it->second;
            }
            if (auto it = defaults.find(name); it != defaults.end()) {
                return it->second;
            }
            return m.str(0);
        },
        true);
}

std::vector<ManifestIssue> validate_fragments(const Json& bundle, const std::string& alias)
{
    std::vector<ManifestIssue> issues;
    for (const auto& [id, f] : members(bundle.get("fragments"))) {
        std::string text = expand_fragment(f, { }, alias);
        auto result = dsl::parse("model {\n" + text + "\n}\n");
        for (const auto& d : result.diagnostics) {
            if (d.severity == dsl::Severity::Error) {
                issues.push_back({ true,
                    "Fragment does not parse: " + d.message + " (line " + std::to_string(d.line - 1)
                        + ")",
                    "fragments." + id });
            }
        }
    }
    return issues;
}

const char* to_string(LicenseStatus status)
{
    switch (status) {
    case LicenseStatus::Allowed:
        return "allowed";
    case LicenseStatus::Restricted:
        return "restricted";
    case LicenseStatus::Disallowed:
        return "disallowed";
    case LicenseStatus::Unknown:
        return "unknown";
    }
    return "unknown";
}

const std::vector<std::string>& allowed_licenses()
{
    static const std::vector<std::string> kAllowed { "MIT", "MIT-0", "Apache-2.0", "BSD-2-Clause",
        "BSD-3-Clause", "ISC", "0BSD", "CC0-1.0", "CC-BY-4.0", "Unlicense" };
    return kAllowed;
}

LicenseCheck check_license(const Json& m)
{
    const std::string* license = string_of(m.get("license"));
    std::string expr = license ? js_trimmed(*license) : "";
    if (expr.empty()) {
        return { LicenseStatus::Unknown, "No licence" };
    }
    static const Regex kUnlicensed("^UNLICENSED$", "i");
    const Json* source = m.get("source");
    const std::string* kind = source ? string_of(source->get("kind")) : nullptr;
    if (kind && *kind == "original" && kUnlicensed.test(expr)) {
        return { LicenseStatus::Allowed, "Original work of this project" };
    }
    // The vendor exceptions: Google and AWS publish their cloud icons for diagrams with no licence
    // of their own, and the built-in gcp and aws libraries ship them as published (their NOTICE
    // files, docs/decisions/the-gcp-library.md, docs/decisions/the-aws-library.md). Only a manifest
    // that names that library and the vendor's page, without extra terms.
    struct VendorIcons {
        std::string_view license, library, url, reason;
    };
    static constexpr VendorIcons kVendorIcons[] = {
        { "LicenseRef-AWS-Architecture-Icons", "aws", "https://aws.amazon.com/architecture/icons/",
            "AWS's architecture icons, as AWS publishes them for diagrams" },
        { "LicenseRef-Google-Cloud-Icons", "gcp", "https://cloud.google.com/icons",
            "Google's Google Cloud icons, as Google publishes them for diagrams" },
    };
    const std::string* vendor_notes = string_of(m.get("licenseNotes"));
    if (source && (!vendor_notes || js_trim(*vendor_notes).empty())) {
        const std::string name = js_string(m.get("name")), url = js_string(source->get("url"));
        for (const VendorIcons& v : kVendorIcons) {
            if (expr == v.license && name == v.library && url == v.url) {
                return { LicenseStatus::Allowed, std::string(v.reason) };
            }
        }
    }
    static const Regex kParens("[()]", "g");
    static const Regex kOr("\\s+OR\\s+", "i");
    static const Regex kAnd("\\s+AND\\s+", "i");
    static const Regex kPlus("\\+$");
    std::vector<std::vector<std::string>> alternatives;
    for (const auto& alt : kOr.split(kParens.replace(expr, " ", true))) {
        std::vector<std::string> ids;
        for (const auto& x : kAnd.split(alt)) {
            ids.push_back(kPlus.replace(js_trimmed(x), "", false));
        }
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
        if (notes && !js_trim(*notes).empty()) {
            return { LicenseStatus::Restricted, expr + " with extra terms: " + js_trimmed(*notes) };
        }
        return { LicenseStatus::Allowed, expr };
    }
    static const Regex kDisallowed(
        "^(CC-BY(-SA)?-NC|CC-BY(-NC)?-ND|GPL|AGPL|LGPL|SSPL|BUSL|proprietary)", "i");
    if (std::all_of(alternatives.begin(), alternatives.end(), [&](const auto& alt) {
            return std::any_of(alt.begin(), alt.end(),
                [&](const std::string& id) { return kDisallowed.test(id); });
        })) {
        return { LicenseStatus::Disallowed, expr + " is not a licence libraries can ship under" };
    }
    return { LicenseStatus::Unknown, expr + " is not on the allow-list" };
}

} // namespace dd::library
