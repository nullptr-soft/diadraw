// A kind's label drawn as a second line under its elements' names (`kindLabel` in a library's
// manifest): a Google Cloud product's "Cloud SQL" under "Orders". Private to the render module.
// See docs/decisions/a-kind-can-draw-its-label-under-the-name.md.

#pragma once

#include "diadraw/model/model.hpp"
#include "diadraw/render/svg.hpp"

namespace dd {

/// Writes the label of `kind` (the element's library kind, or null) as the element's type line,
/// the line C4 writes its type on: one classifier, `Cloud SQL: PostgreSQL 15`, which the
/// classifier line under the name brackets. An element whose name is the label, or whose name is
/// not written (the last part of its id), draws the label once, as its name, unless the kind hides
/// its name (`hideName`). An element that keeps an imported look is left as it is.
///
/// Without `line` (the element's style says `kindText false`), the type line is not written: only
/// a name that is not written is still the label.
///
/// Returns whether the kind draws its label (`kindLabel`), so that no other type line
/// (add_c4_type) is written as well.
[[nodiscard]] bool add_kind_label(Element& element, const KindArt* kind, bool line);

} // namespace dd
