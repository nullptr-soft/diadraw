#pragma once

namespace dd {

/// A visitor made of lambdas, one per alternative: `std::visit(overloaded{[](A&) {}, [](B&) {}},
/// v)`.
template <class... F> struct overloaded : F... {
    using F::operator()...;
};
/// Lets the compiler work out the lambdas' types from `overloaded { … }`.
template <class... F> overloaded(F...) -> overloaded<F...>;

} // namespace dd
