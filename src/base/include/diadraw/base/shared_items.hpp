#pragma once

#include <cassert>
#include <compare>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

namespace dd {

/// A list of items each of which other lists, or a model's maps (OrderedMap), may share: a view's
/// elements are the model's own, but for those the view draws otherwise. It reads as a list of
/// `const T`; an item is changed by putting another in its place (set, update), which the others
/// that share it do not see. Items are never null.
template <class T> class SharedItems {
public:
    using Ptr = std::shared_ptr<const T>;

    /// Reads the items in their order. It holds until the list changes; a reference to an item
    /// holds for as long as something has the item.
    class const_iterator {
    public:
        using iterator_concept = std::random_access_iterator_tag;
        using iterator_category = std::random_access_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = const T*;
        using reference = const T&;

        const_iterator() = default;
        explicit const_iterator(typename std::vector<Ptr>::const_iterator at)
            : at_(at)
        {
        }
        reference operator*() const { return **at_; }
        pointer operator->() const { return at_->get(); }
        reference operator[](difference_type n) const { return *at_[n]; }
        const_iterator& operator++() { return *this += 1; }
        const_iterator& operator--() { return *this += -1; }
        const_iterator operator++(int) { return std::exchange(*this, *this + 1); }
        const_iterator operator--(int) { return std::exchange(*this, *this - 1); }
        const_iterator& operator+=(difference_type n)
        {
            at_ += n;
            return *this;
        }
        const_iterator& operator-=(difference_type n) { return *this += -n; }
        friend const_iterator operator+(const_iterator it, difference_type n) { return it += n; }
        friend const_iterator operator+(difference_type n, const_iterator it) { return it += n; }
        friend const_iterator operator-(const_iterator it, difference_type n) { return it -= n; }
        friend difference_type operator-(const_iterator a, const_iterator b)
        {
            return a.at_ - b.at_;
        }
        bool operator==(const const_iterator&) const = default;
        /// By their places: a vector's iterators have no `<=>` in every standard library.
        friend std::strong_ordering operator<=>(const_iterator a, const_iterator b)
        {
            return (a.at_ - b.at_) <=> 0;
        }

    private:
        typename std::vector<Ptr>::const_iterator at_;
    };
    using iterator = const_iterator;
    using value_type = T;
    using size_type = std::size_t;
    using const_reference = const T&;

    SharedItems() = default;
    /// A list of its own items.
    SharedItems(std::initializer_list<T> items) { append(std::vector<T>(items)); }

    [[nodiscard]] std::size_t size() const noexcept { return items_.size(); }
    [[nodiscard]] bool empty() const noexcept { return items_.empty(); }
    [[nodiscard]] const_iterator begin() const { return const_iterator(items_.begin()); }
    [[nodiscard]] const_iterator end() const { return const_iterator(items_.end()); }
    [[nodiscard]] const T& operator[](std::size_t i) const { return *items_[i]; }
    /// The item at `i`; throws std::out_of_range past the end, as a vector does.
    [[nodiscard]] const T& at(std::size_t i) const { return *items_.at(i); }
    [[nodiscard]] const T& front() const { return *items_.front(); }
    [[nodiscard]] const T& back() const { return *items_.back(); }
    /// The item at `i` itself, for another list to share.
    [[nodiscard]] const Ptr& shared(std::size_t i) const { return items_[i]; }

    void reserve(std::size_t n) { items_.reserve(n); }
    void clear() { items_.clear(); }
    /// Adds an item another holds, which is not copied.
    void push_back(Ptr item)
    {
        assert(item);
        items_.push_back(std::move(item));
    }
    /// Adds an item of its own.
    void push_back(T item) { items_.push_back(std::make_shared<const T>(std::move(item))); }
    /// Adds each of `items`, as its own.
    void append(std::vector<T> items)
    {
        items_.reserve(items_.size() + items.size());
        for (T& item : items) {
            push_back(std::move(item));
        }
    }
    /// Puts `item` at `i` instead of what is there.
    void set(std::size_t i, T item) { items_[i] = std::make_shared<const T>(std::move(item)); }
    /// The same for an item another holds.
    void set(std::size_t i, Ptr item)
    {
        assert(item);
        items_[i] = std::move(item);
    }
    /// Puts at `i` a copy of what is there as `change(T&)` leaves it.
    template <class Change> void update(std::size_t i, Change change)
    {
        T copy = *items_[i];
        change(copy);
        set(i, std::move(copy));
    }
    /// Takes out the item `at` points to.
    void erase(const_iterator at) { items_.erase(items_.begin() + (at - begin())); }
    /// Takes out every item `pred(const T&)` holds for, and says how many those were.
    template <class Pred> std::size_t erase_if(Pred pred)
    {
        return std::erase_if(items_, [&](const Ptr& item) { return pred(*item); });
    }

    /// Whether both have equal items in the same order, shared or not.
    bool operator==(const SharedItems& other) const
    {
        if (size() != other.size()) {
            return false;
        }
        for (std::size_t i = 0; i < size(); ++i) {
            if (items_[i] != other.items_[i] && !(*items_[i] == *other.items_[i])) {
                return false;
            }
        }
        return true;
    }

private:
    std::vector<Ptr> items_;
};

} // namespace dd
