#pragma once

// What more than one of the library's sources uses: an id as a title, the facts a library's lines
// give their targets, whether a manifest has a kind of a name, and a notation's drawing of a kind
// laid over the kind's own entry, without the keys that are the kind's own. JavaScript's String,
// Number and truthiness of a JSON value are `Json`'s own (base/json.hpp).

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"

namespace dd::library {

/// `s` without the white space JavaScript's trim() takes off.
inline std::string js_trimmed(std::string_view s) { return std::string(js_trim(s)); }

/// Whether a manifest's `kinds` has one named `name`: a name in `connects` is the library's kind
/// when it does, else a built-in kind.
[[nodiscard]] inline bool library_has_kind(const Json* kinds, std::string_view name)
{
    return kinds && kinds->is_object() && kinds->get(name) != nullptr;
}

/// What a manifest's kind says of `canContain`; nothing when it leaves it to the kind it is built
/// on.
[[nodiscard]] inline std::optional<bool> said_can_contain(const Json& kind)
{
    const Json* said = kind.is_object() ? kind.get("canContain") : nullptr;
    return said && said->is_bool() ? std::optional(said->as_bool()) : std::nullopt;
}

/// The members of a JSON object, or none.
[[nodiscard]] inline const Json::Object& members(const Json* v)
{
    static const Json::Object kEmpty;
    return v && v->is_object() ? v->as_object() : kEmpty;
}

/// An id as a title: `order_line` is "Order line", `orderLine` "Order Line".
[[nodiscard]] inline std::string title_case(std::string_view id)
{
    static const js::Regex kUnderscore("_", "g");
    static const js::Regex kCamel("([a-z])([A-Z])", "g");
    static const js::Regex kFirst("^\\w");
    std::string s = kUnderscore.replace(id, " ", true);
    s = kCamel.replace(s, "$1 $2", true);
    return kFirst.replace(s, [](const js::Match& m) { return js::to_upper(m.view(0)); }, false);
}

/// The facts a library's relationship kinds give their targets (`targetFacts`): `weak`.
[[nodiscard]] inline std::set<std::string, std::less<>> given_facts(const Json& lib)
{
    std::set<std::string, std::less<>> given;
    if (!lib.is_object()) {
        return given;
    }
    for (const auto& [_, r] : members(lib.get("relationships"))) {
        for (const auto& [line_fact, target] :
            members(r.is_object() ? r.get("targetFacts") : nullptr)) {
            if (const std::string* t = string_of(&target)) {
                given.insert(*t);
            }
        }
    }
    return given;
}

// The keys that say what a kind is rather than how it is drawn: a notation's drawing of a kind
// may not set them (validate_manifest reports them), and drawn_by leaves them out.
inline constexpr std::array<std::string_view, 13> kKindsOwn { "label", "description", "category",
    "keywords", "stereotype", "kind", "facts", "compartments", "closed", "canContain", "abstract",
    "on", "owns" };

/// Whether a notation's drawing never replaces this key of a kind.
[[nodiscard]] inline bool kinds_own(std::string_view key)
{
    return std::ranges::find(kKindsOwn, key) != kKindsOwn.end();
}

/// The same for a relationship kind's drawing.
[[nodiscard]] inline bool relationship_kinds_own(std::string_view key)
{
    return key == "ends" || key == "facts" || key == "label" || key == "description"
        || key == "targetFacts" || key == "participationEnd" || key == "twoWay" || key == "row";
}

/// `over`'s keys laid over `entry`'s: they win, and its `style` keys win one by one. `skip` leaves
/// keys out, and so is a null (which validate_manifest reports): a drawing cannot clear a key.
[[nodiscard]] inline Json laid_over(
    const Json& entry, const Json& over, bool (*skip)(std::string_view) = nullptr)
{
    Json out = entry;
    for (const auto& [key, value] : over.as_object()) {
        if (value.is_null() || (skip && skip(key))) {
            continue;
        }
        if (key == "style" && value.is_object()) {
            const Json* own = entry.get("style");
            Json style = own && own->is_object() ? *own : Json::object();
            for (const auto& [k, v] : value.as_object()) {
                if (!v.is_null()) {
                    style.set(k, v);
                }
            }
            out.set("style", std::move(style));
        } else {
            out.set(key, value);
        }
    }
    return out;
}

} // namespace dd::library
