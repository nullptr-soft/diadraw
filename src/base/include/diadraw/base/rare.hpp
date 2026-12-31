#pragma once

#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

namespace dd {

/// An optional for a value that is seldom there: unset, it takes a pointer and not the room of a
/// `T`. A value it holds is on the heap, and copied with it.
///
/// It is used as a `std::optional` is, and is read as one where a function takes one, without a
/// copy. A moved-from Rare holds nothing, where a moved-from optional still holds a value.
template <class T> class Rare {
public:
    /// Holds nothing.
    Rare() noexcept = default;
    /// Holds nothing.
    Rare(std::nullopt_t) noexcept { }
    /// Holds a `T` made of `value`.
    template <class U = T>
        requires(std::is_convertible_v<U&&, T> && !std::is_same_v<std::remove_cvref_t<U>, Rare>
            && !std::is_same_v<std::remove_cvref_t<U>, std::optional<T>>)
    Rare(U&& value)
        : value_(std::make_unique<std::optional<T>>(std::in_place, std::forward<U>(value)))
    {
    }
    /// Holds what `value` does. Explicit, so that `set ? rare : optional` has one meaning.
    explicit Rare(std::optional<T> value)
        : value_(value ? std::make_unique<std::optional<T>>(std::move(value)) : nullptr)
    {
    }
    /// Holds a copy of what `other` does.
    Rare(const Rare& other)
        : value_(other.value_ ? std::make_unique<std::optional<T>>(*other.value_) : nullptr)
    {
    }
    /// Takes what `other` holds.
    Rare(Rare&& other) noexcept = default;
    /// Holds a copy of what `other` does.
    Rare& operator=(const Rare& other)
    {
        if (this != &other) {
            value_ = other.value_ ? std::make_unique<std::optional<T>>(*other.value_) : nullptr;
        }
        return *this;
    }
    /// Takes what `other` holds.
    Rare& operator=(Rare&& other) noexcept = default;
    /// Holds `value`, in the room it has when it holds one already.
    template <class U>
        requires(std::is_convertible_v<U&&, T> && !std::is_same_v<std::remove_cvref_t<U>, Rare>
            && !std::is_same_v<std::remove_cvref_t<U>, std::optional<T>>)
    Rare& operator=(U&& value)
    {
        if (value_) {
            **value_ = std::forward<U>(value);
        } else {
            emplace(std::forward<U>(value));
        }
        return *this;
    }
    /// Holds what `value` does.
    template <class O>
        requires std::is_same_v<std::remove_cvref_t<O>, std::optional<T>>
    Rare& operator=(O&& value)
    {
        return *this = Rare(std::optional<T>(std::forward<O>(value)));
    }
    ~Rare() = default;

    /// Whether it holds a value.
    [[nodiscard]] bool has_value() const noexcept { return value_ != nullptr; }
    /// Whether it holds a value.
    explicit operator bool() const noexcept { return has_value(); }

    /// The value, which must be there.
    [[nodiscard]] T& operator*() noexcept { return **value_; }
    /// The value, which must be there.
    [[nodiscard]] const T& operator*() const noexcept { return **value_; }
    /// A member of the value, which must be there.
    [[nodiscard]] T* operator->() noexcept { return &**value_; }
    /// A member of the value, which must be there.
    [[nodiscard]] const T* operator->() const noexcept { return &**value_; }

    /// A copy of the value, or `other` when there is none.
    template <class U> [[nodiscard]] T value_or(U&& other) const
    {
        return value_ ? **value_ : static_cast<T>(std::forward<U>(other));
    }

    /// What it holds, as an optional. While this is unset, that is an empty one, which stays empty
    /// when this gets a value. While it is set, the reference stays valid until this is given an
    /// optional, a Rare or nothing, or is emplaced, taken from or destroyed.
    operator const std::optional<T>&() const& noexcept { return value_ ? *value_ : kNone; }
    /// Not of a temporary, whose optional would go with it: take() that one, or copy it.
    operator const std::optional<T>&() const&& = delete;
    /// What it held, moved out of it; it holds nothing then.
    [[nodiscard]] std::optional<T> take()
    {
        const std::unique_ptr<std::optional<T>> held = std::move(value_);
        return held ? std::move(*held) : std::nullopt;
    }

    /// Holds a new `T` made of `args`.
    template <class... Args> T& emplace(Args&&... args)
    {
        value_ = std::make_unique<std::optional<T>>(std::in_place, std::forward<Args>(args)...);
        return **value_;
    }
    /// Lets go of the value, if there is one.
    void reset() noexcept { value_.reset(); }

    /// Whether both hold nothing, or equal values.
    friend bool operator==(const Rare& a, const Rare& b)
    {
        return a.value_ && b.value_ ? **a.value_ == **b.value_ : !a.value_ && !b.value_;
    }
    /// Whether both hold nothing, or equal values.
    friend bool operator==(const Rare& a, const std::optional<T>& b)
    {
        return a.value_ ? b && **a.value_ == *b : !b;
    }
    /// Whether it holds a value equal to `b`.
    template <class U>
        requires(std::is_convertible_v<const U&, T> && !std::is_same_v<U, Rare>
            && !std::is_same_v<U, std::optional<T>> && !std::is_same_v<U, std::nullopt_t>)
    friend bool operator==(const Rare& a, const U& b)
    {
        return a.value_ && **a.value_ == b;
    }
    /// Whether it holds nothing.
    friend bool operator==(const Rare& a, std::nullopt_t) noexcept { return !a.value_; }

private:
    static inline constinit const std::optional<T> kNone;

    /// Null for nothing; an optional it points at always holds a value.
    std::unique_ptr<std::optional<T>> value_;
};

} // namespace dd
