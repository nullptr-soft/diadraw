#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/result.hpp"

namespace dd {

/// A small JSON value, used at the edges: the C ABI, the WASM bindings and parity tests.
///
/// Objects keep their members in insertion order, as JavaScript objects do, because the order of
/// model maps is meaningful (it is the order elements print in). `dump_sorted()` prints with keys
/// sorted, for canonical comparisons. Equality ignores member order. Numbers are doubles, printed
/// the way JavaScript prints them.
class Json {
public:
    using Array = std::vector<Json>;
    using Member = std::pair<std::string, Json>;
    using Object = std::vector<Member>;

    Json() = default; // null
    /// Null.
    Json(std::nullptr_t) { }
    /// `true` or `false`.
    Json(bool b)
        : v_(b)
    {
    }
    /// A number.
    Json(double d)
        : v_(d)
    {
    }
    /// A number.
    Json(int i)
        : v_(static_cast<double>(i))
    {
    }
    /// A number; past 2^53 it loses its last digits, as in JavaScript.
    Json(std::int64_t i)
        : v_(static_cast<double>(i))
    {
    }
    /// A number; past 2^53 it loses its last digits, as in JavaScript.
    Json(std::size_t i)
        : v_(static_cast<double>(i))
    {
    }
    /// A string.
    Json(const char* s)
        : v_(std::string(s))
    {
    }
    /// A string.
    Json(std::string s)
        : v_(std::move(s))
    {
    }
    /// A string.
    Json(std::string_view s)
        : v_(std::string(s))
    {
    }
    /// An array of `a`'s items.
    Json(Array a)
        : v_(std::make_shared<Array>(std::move(a)))
    {
    }
    /// An object of `o`'s members, in their order. The keys must be unique.
    Json(Object o)
        : v_(std::make_shared<Object>(std::move(o)))
    {
    }

    /// An empty array.
    static Json array() { return Json(Array { }); }
    /// An empty object.
    static Json object() { return Json(Object { }); }

    /// Whether this is null.
    [[nodiscard]] bool is_null() const { return v_.index() == 0; }
    /// Whether this is `true` or `false`.
    [[nodiscard]] bool is_bool() const { return v_.index() == 1; }
    /// Whether this is a number.
    [[nodiscard]] bool is_number() const { return v_.index() == 2; }
    /// Whether this is a string.
    [[nodiscard]] bool is_string() const { return v_.index() == 3; }
    /// Whether this is an array.
    [[nodiscard]] bool is_array() const { return v_.index() == 4; }
    /// Whether this is an object.
    [[nodiscard]] bool is_object() const { return v_.index() == 5; }

    /// The value of a boolean; throws std::bad_variant_access for anything else, as every `as_`
    /// does.
    [[nodiscard]] bool as_bool() const { return std::get<1>(v_); }
    /// The value of a number.
    [[nodiscard]] double as_number() const { return std::get<2>(v_); }
    /// The text of a string.
    [[nodiscard]] const std::string& as_string() const { return std::get<3>(v_); }
    /// The items of an array.
    [[nodiscard]] const Array& as_array() const { return *std::get<4>(v_); }
    /// The members of an object, in the order they were added.
    [[nodiscard]] const Object& as_object() const { return *std::get<5>(v_); }
    /// The items of an array, to change: a copy of its own when another value shares them.
    Array& as_array() { return mutable_array(); }
    /// The members of an object, to change: a copy of its own when another value shares them.
    Object& as_object() { return mutable_object(); }

    /// Object member, or nullptr when this is not an object or the key is absent.
    [[nodiscard]] const Json* get(std::string_view key) const;
    /// The string member `key`, or "" when it is missing or not a string.
    [[nodiscard]] std::string string_at(std::string_view key) const;

    /// JavaScript's `String(v)`: `null`, `true`, numbers as JavaScript prints them, arrays joined
    /// by commas (null items empty), objects as `[object Object]`.
    [[nodiscard]] std::string js_string() const;
    /// JavaScript's `Number(v)`.
    [[nodiscard]] double js_number() const;
    /// JavaScript's truthiness: false for null, false, 0, NaN and "".
    [[nodiscard]] bool js_truthy() const;
    /// Sets an object member (this must be an object).
    Json& set(std::string key, Json value);
    /// Appends an object member without looking for an existing one: for keys known to be unique,
    /// such as the ids of a model map, where `set` would make building the object quadratic.
    Json& add(std::string key, Json value);
    /// Appends to an array (this must be an array).
    Json& push(Json value);

    /// The JSON text on one line, with members in their order.
    [[nodiscard]] std::string dump() const;
    /// The JSON text on one line, with the members of every object sorted by key.
    [[nodiscard]] std::string dump_sorted() const;
    /// `JSON.stringify(value, null, indent)`.
    [[nodiscard]] std::string dump_pretty(int indent) const;
    /// Reads JSON text. The error says what is wrong and at which byte.
    static Result<Json> parse(std::string_view text);

    friend bool operator==(const Json& a, const Json& b);

private:
    Array& mutable_array();
    Object& mutable_object();
    void dump_to(std::string& out, bool sorted) const;
    void dump_pretty_to(std::string& out, int indent, int depth) const;

    std::variant<std::monostate, bool, double, std::string, std::shared_ptr<Array>,
        std::shared_ptr<Object>>
        v_;
};

/// `v->js_string()`, or `undefined` for a missing value.
[[nodiscard]] std::string js_string(const Json* v);
/// `v->js_number()`, or NaN for a missing value.
[[nodiscard]] double js_number(const Json* v);
/// `v->js_truthy()`, or false for a missing value.
[[nodiscard]] bool js_truthy(const Json* v);
/// The string a value holds, or nullptr when it is missing or not a string.
[[nodiscard]] inline const std::string* string_of(const Json* v)
{
    return v && v->is_string() ? &v->as_string() : nullptr;
}

/// Writes a JSON string literal (with quotes) for `s`.
void append_json_string(std::string& out, std::string_view s);
/// Formats a number for JSON: as JavaScript's `String(n)`, with non-finite values as `null`.
std::string format_number(double d);
/// format_number without an exponent (`0.0000001`, not `1e-7`), for a text whose numbers have none.
std::string plain_number(double d);
/// JavaScript's `String(n)`, including `NaN` and `Infinity`.
std::string js_number_string(double d);
/// JavaScript's `Math.round`: halves round up, towards +∞.
double js_round(double x);
/// Rounded to two decimals with js_round, as the TypeScript implementation rounds coordinates.
[[nodiscard]] double round2(double v);
/// A coordinate as SVG output writes it: round2, as JavaScript's `String(n)`.
[[nodiscard]] std::string coordinate_string(double v);

} // namespace dd
