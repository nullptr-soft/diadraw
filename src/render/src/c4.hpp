// What the renderer draws for the C4 model: a C4 element's type line, `[Container: Java]`, and a
// deployment node's instance count in its corner. Private to the render module.

#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "diadraw/model/model.hpp"
#include "diadraw/render/svg.hpp"

namespace dd {

/// The type C4 writes (`Software System`, `Container`) for an element of `kind` (its kind after the
/// declared kinds it comes down to; `art`, its library kind, or null), or nullopt for a kind that
/// is not C4's. A legend names C4's built-in kinds by it.
[[nodiscard]] std::optional<std::string> c4_type(std::string_view kind, const KindArt* art);

/// Writes the element's classifiers as C4 draws an element's type: one classifier,
/// `Container: Java, Spring`, which the classifier line brackets. An element of C4's kinds
/// (person, system, container, component, database, queue, or a kind of the c4 library, which
/// `kind` is) gets it; others, and an element that keeps an imported look, are left as they are.
void add_c4_type(Element& element, const KindArt* kind);

/// What C4 adds over an element's drawing in box `b`: a `c4:node`'s `instances`, `x3`, in its
/// bottom right corner. Empty for anything else.
[[nodiscard]] std::string c4_extras(
    const Element& element, std::string_view notation, const Box& b, const Theme& t);

} // namespace dd
