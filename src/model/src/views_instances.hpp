// The lines a view draws between the c4 library's instances. Private to the model module.

#pragma once

#include "diadraw/model/views.hpp"

namespace dd {

/// Adds to `out.relationships` a line between two `c4:instance`s in the same `c4:environment`
/// wherever the model has one between what they are `of`: a line between those elements, or
/// between elements inside them (as a view lifts a line to the boxes it draws). Each takes that
/// line's label, classifiers, kind, tags and look, and is `implied`: it is drawn, not written.
/// The blocks that name the line name its copies too (rules added to `out.styles`). Its ends are
/// where the view draws the instances (`members`, as drawn_at has it), so a view that draws only
/// the nodes draws the line between the nodes. A line the view already draws between the same
/// two boxes (a written line, or one lifted to them) wins. Between two instances drawn as
/// themselves every line between what they are of is drawn; otherwise, as for a lifted line,
/// the first in model order. A view of a scenario draws its steps, not these.
void add_instance_lines(const Model& model, const ViewMembers& members, ResolvedView& out);

}  // namespace dd
