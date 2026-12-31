#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dd {

/// Hash and equality that let `unordered_map<std::string, …>` be searched with a `string_view`.
struct StringHash {
    using is_transparent = void;
    /// The hash of `s`, the same for a string and a view of it.
    std::size_t operator()(std::string_view s) const noexcept
    {
        return std::hash<std::string_view> { }(s);
    }
};

/// A string-keyed map that remembers insertion order, like a JavaScript object.
///
/// Copies share one table until one of them changes, and the one that changes first copies the
/// table for itself: a pointer for each value (`shared_ptr<const V>`), not the values. That makes
/// model snapshots cheap: an operation copies the maps it changes and shares every value it does
/// not touch. Copies may be used on different threads, as copies of a standard container may.
///
/// Replacing a key keeps its position; erasing and re-adding moves it to the end, exactly as
/// `delete obj[k]; obj[k] = v` does in JavaScript. Any change ends the map's iterators; a pointer
/// to a value holds until that value is replaced or erased.
template <class V> class OrderedMap {
public:
    using Ptr = std::shared_ptr<const V>;

private:
    struct Entry {
        std::string key;
        Ptr value;
        std::uint32_t hash;
    };
    /// The entries in order, and a hash table of their positions: each key is stored once.
    struct Table {
        std::vector<Entry> entries;
        /// An entry's position plus one, at the first free slot from its hash on; 0 is free. The
        /// size is a power of two, and at least a quarter of the slots are free.
        std::vector<std::uint32_t> slots;
    };

public:
    class const_iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = V;
        using difference_type = std::ptrdiff_t;
        using pointer = const V*;
        using reference = const V&;

        const_iterator() = default;
        /// An iterator at the entry `at`; begin() and end() make these.
        explicit const_iterator(const Entry* at)
            : at_(at)
        {
        }
        /// The value of the entry, without its key.
        reference operator*() const { return *at_->value; }
        /// A member of the entry's value.
        pointer operator->() const { return at_->value.get(); }
        /// Goes to the next entry, in insertion order.
        const_iterator& operator++()
        {
            ++at_;
            return *this;
        }
        /// Goes to the next entry and returns an iterator at the one before.
        const_iterator operator++(int)
        {
            auto copy = *this;
            ++at_;
            return copy;
        }
        bool operator==(const const_iterator&) const = default;

    private:
        const Entry* at_ = nullptr;
    };

    /// How many entries there are.
    [[nodiscard]] std::size_t size() const noexcept { return entries().size(); }
    /// Whether there are none.
    [[nodiscard]] bool empty() const noexcept { return entries().empty(); }
    /// The first value, in insertion order.
    [[nodiscard]] const_iterator begin() const { return const_iterator(entries().data()); }
    /// Past the last value.
    [[nodiscard]] const_iterator end() const
    {
        return const_iterator(entries().data() + entries().size());
    }

    /// The value for a key, or nullptr. It lives while this map, or a copy that shares it, holds
    /// it.
    [[nodiscard]] const V* find(std::string_view key) const
    {
        const std::size_t at = position(key, hash_of(key));
        return at == kNone ? nullptr : entries()[at].value.get();
    }
    /// Whether there is a value for `key`.
    [[nodiscard]] bool contains(std::string_view key) const
    {
        return position(key, hash_of(key)) != kNone;
    }

    /// The shared pointer for a key, for callers that want to keep a value alive cheaply.
    [[nodiscard]] Ptr get(std::string_view key) const
    {
        const std::size_t at = position(key, hash_of(key));
        return at == kNone ? nullptr : entries()[at].value;
    }

    /// Inserts or replaces; a replaced key keeps its position.
    void set(std::string key, V value)
    {
        set(std::move(key), std::make_shared<const V>(std::move(value)));
    }
    /// The same for a value that is already shared, which is not copied.
    void set(std::string key, Ptr value)
    {
        const std::uint32_t hash = hash_of(key);
        const std::size_t at = position(key, hash);
        if (at != kNone) {
            own().entries[at].value = std::move(value);
            return;
        }
        Table& table = own(1);
        const std::size_t count = table.entries.size() + 1;
        if (count > table.slots.size() / 4 * 3) {
            index(table, count);
        }
        table.entries.push_back(Entry { std::move(key), std::move(value), hash });
        take_slot(table, count - 1);
    }

    /// Removes a key and says whether it was there. Costs a step for every entry, unless it is the
    /// last.
    bool erase(std::string_view key)
    {
        const std::size_t at = position(key, hash_of(key));
        if (at == kNone) {
            return false;
        }
        Table& table = own();
        if (at + 1 == table.entries.size()) {
            free_slot(table, at);
            table.entries.pop_back();
            return true;
        }
        table.entries.erase(table.entries.begin() + static_cast<std::ptrdiff_t>(at));
        index(table, table.entries.size()); // every later position is one less
        return true;
    }

    /// Erases every entry `pred(key, value)` holds for, keeping the others in their order, in one
    /// pass: erase() of each would move the entries after it every time. Returns how many it
    /// erased. `pred` must not throw or change the map: the entries are moved while it runs, and a
    /// throw part way would leave the index out of step with them (no exception guarantee then).
    template <class Pred> std::size_t erase_if(Pred pred)
    {
        const auto erased
            = [&](const Entry& entry) { return pred(entry.key, std::as_const(*entry.value)); };
        std::size_t first = 0;
        while (first < size() && !erased(entries()[first])) {
            ++first;
        }
        if (first == size()) {
            return 0; // and the table stays shared
        }
        Table& table = own();
        std::size_t kept = first;
        for (std::size_t i = first + 1; i < table.entries.size(); ++i) {
            if (!erased(table.entries[i])) {
                table.entries[kept++] = std::move(table.entries[i]);
            }
        }
        return keep_first(table, kept);
    }

    /// Gives the value at `from` the key `to`, keeping its position. False when `from` is missing
    /// or `to` is taken by another value.
    bool rename(std::string_view from, std::string to)
    {
        const std::size_t at = position(from, hash_of(from));
        if (at == kNone) {
            return false;
        }
        if (from == to) {
            return true;
        }
        if (contains(to)) {
            return false;
        }
        Table& table = own();
        free_slot(table, at);
        set_key(table.entries[at], std::move(to));
        take_slot(table, at);
        return true;
    }

    /// Renames several keys at once, each value keeping its position, so a chain (`a` to `b` while
    /// `b` becomes `c`) works. A missing `from` is skipped; a value whose `to` is kept by a value
    /// that is not renamed, or was given to an earlier rename, is dropped.
    void rename_all(const std::vector<std::pair<std::string, std::string>>& renames)
    {
        std::vector<std::pair<std::size_t, std::string>> moving;
        std::vector<bool> moves(size());
        for (const auto& [from, to] : renames) {
            const std::size_t at = position(from, hash_of(from));
            if (at != kNone && !moves[at]) {
                moves[at] = true;
                moving.emplace_back(at, to);
            }
        }
        if (moving.empty()) {
            return;
        }
        std::vector<bool> dropped(size());
        Table& table = own();
        for (const auto& [at, to] : moving) {
            free_slot(table, at);
        }
        for (auto& [at, to] : moving) {
            if (contains(to)) {
                dropped[at] = true;
                continue;
            }
            set_key(table.entries[at], std::move(to));
            take_slot(table, at);
        }
        std::size_t kept = 0;
        for (std::size_t i = 0; i < table.entries.size(); ++i) {
            if (dropped[i]) {
                continue;
            }
            if (kept != i) {
                table.entries[kept] = std::move(table.entries[i]); // never onto itself
            }
            ++kept;
        }
        if (kept < table.entries.size()) {
            keep_first(table, kept);
        }
    }

    /// Calls `f(key, value)` for each entry, in insertion order, without copying the keys.
    template <class F> void for_each_entry(F&& f) const
    {
        for (const Entry& entry : entries()) {
            f(std::string_view(entry.key), *entry.value);
        }
    }

    /// Keys in insertion order.
    [[nodiscard]] std::vector<std::string> keys() const
    {
        std::vector<std::string> out;
        out.reserve(size());
        for (const Entry& entry : entries()) {
            out.push_back(entry.key);
        }
        return out;
    }

    /// Same keys with equal values, in any order (JavaScript `toEqual` semantics).
    friend bool operator==(const OrderedMap& a, const OrderedMap& b)
    {
        if (a.table_ == b.table_) {
            return true;
        }
        if (a.size() != b.size()) {
            return false;
        }
        for (const Entry& entry : a.entries()) {
            const std::size_t at = b.position(entry.key, entry.hash);
            if (at == kNone) {
                return false;
            }
            const Ptr& other = b.entries()[at].value;
            if (entry.value != other && !(*entry.value == *other)) {
                return false;
            }
        }
        return true;
    }

private:
    static constexpr std::size_t kNone = static_cast<std::size_t>(-1);

    /// The hash of `key`, folded to 32 bits.
    static std::uint32_t hash_of(std::string_view key) noexcept
    {
        const std::size_t hash = std::hash<std::string_view> { }(key);
        return static_cast<std::uint32_t>(hash ^ (hash >> (sizeof(hash) * 4)));
    }

    /// The slots for this many entries: at most three in four are taken.
    static std::size_t slots_for(std::size_t entries) noexcept
    {
        std::size_t slots = 8;
        while (entries > slots / 4 * 3) {
            slots *= 2;
        }
        return slots;
    }

    /// Gives an entry another key; the caller frees its slot before and takes one after.
    static void set_key(Entry& entry, std::string key)
    {
        entry.hash = hash_of(key);
        entry.key = std::move(key);
    }

    /// Builds the slots again, with room for `count` entries.
    static void index(Table& table, std::size_t count)
    {
        table.slots.assign(slots_for(count), 0);
        for (std::size_t i = 0; i < table.entries.size(); ++i) {
            take_slot(table, i);
        }
    }

    /// Gives the entry at `at` the first free slot from its hash on.
    static void take_slot(Table& table, std::size_t at)
    {
        const std::size_t mask = table.slots.size() - 1;
        std::size_t slot = table.entries[at].hash & mask;
        while (table.slots[slot] != 0) {
            slot = (slot + 1) & mask;
        }
        table.slots[slot] = static_cast<std::uint32_t>(at + 1);
    }

    /// Frees the slot of the entry at `at`, and moves those after it back where a search would now
    /// stop short of them.
    static void free_slot(Table& table, std::size_t at)
    {
        const std::size_t mask = table.slots.size() - 1;
        std::size_t gap = table.entries[at].hash & mask;
        while (table.slots[gap] != at + 1) {
            gap = (gap + 1) & mask;
        }
        for (std::size_t slot = (gap + 1) & mask; table.slots[slot] != 0;
            slot = (slot + 1) & mask) {
            const std::size_t first = table.entries[table.slots[slot] - 1].hash & mask;
            // How far a search has come at `slot`: did it pass the gap on its way?
            if (((slot - first) & mask) >= ((slot - gap) & mask)) {
                table.slots[gap] = table.slots[slot];
                gap = slot;
            }
        }
        table.slots[gap] = 0;
    }

    /// Drops the entries from `kept` on and builds the slots again. Returns how many it dropped.
    static std::size_t keep_first(Table& table, std::size_t kept)
    {
        const std::size_t dropped = table.entries.size() - kept;
        table.entries.erase(
            table.entries.begin() + static_cast<std::ptrdiff_t>(kept), table.entries.end());
        index(table, kept);
        return dropped;
    }

    /// The entries in order; none when nothing was ever set.
    [[nodiscard]] std::span<const Entry> entries() const noexcept
    {
        return table_ ? std::span<const Entry>(table_->entries) : std::span<const Entry>();
    }

    /// The position of `key`, whose hash is `hash`, or kNone.
    [[nodiscard]] std::size_t position(std::string_view key, std::uint32_t hash) const
    {
        if (!table_ || table_->entries.empty()) {
            return kNone;
        }
        const std::size_t mask = table_->slots.size() - 1;
        for (std::size_t slot = hash & mask;; slot = (slot + 1) & mask) {
            const std::uint32_t taken = table_->slots[slot];
            if (taken == 0) {
                return kNone;
            }
            const Entry& entry = table_->entries[taken - 1];
            if (entry.hash == hash && entry.key == key) {
                return taken - 1;
            }
        }
    }

    /// The table, for this map alone to change: a copy, with room for `more` entries, when other
    /// maps share it.
    Table& own(std::size_t more = 0)
    {
        if (!table_) {
            table_ = std::make_shared<Table>();
        } else if (table_.use_count() != 1) {
            auto copy = std::make_shared<Table>();
            copy->entries.reserve(table_->entries.size() + more);
            copy->entries = table_->entries;
            copy->slots = table_->slots;
            table_ = std::move(copy);
        } else {
            // use_count() orders nothing: wait for what a map on another thread, the last to share
            // the table, read from it before it let go. The libraries' shared_ptr lets go with a
            // release, which this fence pairs with.
            std::atomic_thread_fence(std::memory_order_acquire);
        }
        return *table_;
    }

    /// Null until something is set.
    std::shared_ptr<Table> table_;
};

} // namespace dd
