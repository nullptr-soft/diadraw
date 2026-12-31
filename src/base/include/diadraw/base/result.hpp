#pragma once

#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace dd {

/// An error with a human-readable message. The core never throws across its public API.
struct Error {
    std::string message;
};

/// A value or an error, a small stand-in for C++23 `std::expected`.
template <class T> class [[nodiscard]] Result {
public:
    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(T value)
        : data_(std::move(value))
    {
    }
    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(Error error)
        : data_(std::move(error))
    {
    }

    /// Whether this holds a value.
    [[nodiscard]] bool ok() const noexcept { return data_.index() == 0; }
    /// The same as ok(), for `if (result)`.
    explicit operator bool() const noexcept { return ok(); }

    /// The value. There must be one: with an error this throws std::bad_variant_access.
    T& value() & { return std::get<0>(data_); }
    /// The value, to read.
    const T& value() const& { return std::get<0>(data_); }
    /// The value, moved out of a result that is going away.
    T&& value() && { return std::get<0>(std::move(data_)); }
    /// The same as value().
    T& operator*() & { return value(); }
    /// The same as value().
    const T& operator*() const& { return value(); }
    /// A member of the value.
    T* operator->() { return &value(); }
    /// A member of the value.
    const T* operator->() const { return &value(); }

    /// The error. There must be one.
    [[nodiscard]] const Error& error() const { return std::get<1>(data_); }

private:
    std::variant<T, Error> data_;
};

/// Success or an error, for what gives back nothing else.
template <> class [[nodiscard]] Result<void> {
public:
    /// Success.
    Result() = default;
    // NOLINTNEXTLINE(google-explicit-constructor)
    Result(Error error)
        : error_(std::move(error))
    {
    }

    /// Whether it succeeded.
    [[nodiscard]] bool ok() const noexcept { return !error_; }
    /// The same as ok(), for `if (result)`.
    explicit operator bool() const noexcept { return ok(); }

    /// The error. There must be one: after a success this throws std::bad_optional_access.
    [[nodiscard]] const Error& error() const { return error_.value(); }

private:
    std::optional<Error> error_;
};

/// Builds an `Error` result from string pieces: `fail("Element \"", id, "\" not found")`.
template <class... Parts> Error fail(Parts&&... parts)
{
    std::string message;
    (message.append(std::forward<Parts>(parts)), ...);
    return Error { std::move(message) };
}

} // namespace dd
