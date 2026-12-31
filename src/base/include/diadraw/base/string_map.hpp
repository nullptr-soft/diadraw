#pragma once

// StringMap, a small ordered map of strings. The model's styles and properties are StringMaps.

#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dd {

/// Ordered `key → value` pairs, as a JavaScript `Record<string, string>` keeps them.
class StringMap {
public:
    StringMap() = default;
    /// The pairs in the order given; a later one with the same key replaces the value of the first.
    StringMap(std::initializer_list<std::pair<std::string, std::string>> items)
    {
        for (const auto& [k, v] : items) {
            set(k, v);
        }
    }

    /// The value for `key`, or nullptr. Looks at each pair in turn, which is fast for the few there
    /// are.
    [[nodiscard]] const std::string* find(std::string_view key) const
    {
        for (const auto& [k, v] : items_) {
            if (k == key) {
                return &v;
            }
        }
        return nullptr;
    }
    /// Adds a pair at the end, or replaces the value where `key` stands.
    void set(std::string key, std::string value)
    {
        for (auto& [k, v] : items_) {
            if (k == key) {
                v = std::move(value);
                return;
            }
        }
        items_.emplace_back(std::move(key), std::move(value));
    }
    /// Removes `key`; whether it was there.
    bool erase(std::string_view key)
    {
        return std::erase_if(items_, [&](const auto& item) { return item.first == key; }) > 0;
    }
    /// Whether there are no pairs.
    [[nodiscard]] bool empty() const { return items_.empty(); }
    /// How many pairs there are.
    [[nodiscard]] std::size_t size() const { return items_.size(); }
    /// The first pair, in insertion order.
    [[nodiscard]] auto begin() const { return items_.begin(); }
    /// Past the last pair.
    [[nodiscard]] auto end() const { return items_.end(); }

    /// Same pairs in any order.
    friend bool operator==(const StringMap& a, const StringMap& b)
    {
        if (a.size() != b.size()) {
            return false;
        }
        for (const auto& [k, v] : a.items_) {
            const std::string* o = b.find(k);
            if (!o || *o != v) {
                return false;
            }
        }
        return true;
    }

private:
    std::vector<std::pair<std::string, std::string>> items_;
};

} // namespace dd
