#pragma once

#include <atomic>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

namespace dd {

/// A vector that its copies share until one of them changes: copying it copies a pointer, whatever
/// it holds. A model's style blocks, themes and kinds are such vectors, which every view resolved
/// from it has too. It reads as a `const std::vector<T>`; all changes go through edit().
template <class T> class SharedVector {
public:
    using value_type = T;
    using size_type = std::size_t;
    using const_reference = const T&;
    using const_iterator = typename std::vector<T>::const_iterator;
    using iterator = const_iterator;

    SharedVector() = default;
    /// Takes `items` over, as one no other shares.
    SharedVector(std::vector<T> items) // NOLINT(google-explicit-constructor): assigned like one
        : items_(items.empty() ? nullptr : std::make_shared<std::vector<T>>(std::move(items)))
    {
    }
    SharedVector(std::initializer_list<T> items)
        : SharedVector(std::vector<T>(items))
    {
    }

    /// The items. The reference holds until this one is changed, assigned to or destroyed.
    [[nodiscard]] const std::vector<T>& get() const&
    {
        static const std::vector<T> none;
        return items_ ? *items_ : none;
    }
    const std::vector<T>& get() const&& = delete; // of a temporary would dangle
    /// The same, for the functions that take a vector.
    operator const std::vector<T>&() const& { return get(); } // NOLINT(google-explicit-constructor)
    operator const std::vector<T>&() const&& = delete;

    /// The items to change: this one's own, copied first if another shares them. The reference
    /// holds until this one is copied, assigned to or destroyed: a change made through it after a
    /// copy would be the copy's too.
    [[nodiscard]] std::vector<T>& edit()
    {
        if (!items_) {
            items_ = std::make_shared<std::vector<T>>();
        } else if (items_.use_count() != 1) {
            items_ = std::make_shared<std::vector<T>>(*items_);
        } else {
            // What the last other owner, on another thread, read is read before this changes it.
            std::atomic_thread_fence(std::memory_order_acquire);
        }
        return *items_;
    }
    /// Adds `item` at the end; one of its own items too.
    void push_back(T item) { edit().push_back(std::move(item)); }
    /// Leaves none; the ones that share the items keep them.
    void clear() { items_.reset(); }

    [[nodiscard]] std::size_t size() const noexcept { return items_ ? items_->size() : 0; }
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }
    [[nodiscard]] const T& operator[](std::size_t i) const { return (*items_)[i]; }
    /// The item at `i`; throws std::out_of_range past the end, as a vector does.
    [[nodiscard]] const T& at(std::size_t i) const { return get().at(i); }
    [[nodiscard]] const T& front() const { return items_->front(); }
    [[nodiscard]] const T& back() const { return items_->back(); }
    [[nodiscard]] const_iterator begin() const { return get().begin(); }
    [[nodiscard]] const_iterator end() const { return get().end(); }

    /// Whether this one and `other` are copies of which neither has changed.
    [[nodiscard]] bool shares_with(const SharedVector& other) const
    {
        return items_ == other.items_;
    }
    bool operator==(const SharedVector& other) const
    {
        return shares_with(other) || get() == other.get();
    }

private:
    std::shared_ptr<std::vector<T>> items_; ///< null for none
};

} // namespace dd
