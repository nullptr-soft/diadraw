#pragma once

namespace dd {

/// A visitor made of lambdas, one per alternative: `std::visit(overloaded{[](A&) {}, [](B&) {}},
/// v)`.
template <class... F> struct overloaded : F... {
    using F::operator()...;
};
template <class... F> overloaded(F...) -> overloaded<F...>;

} // namespace dd
