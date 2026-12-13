#pragma once

// A view's legend (`legend [name] [anchor] [{ look }]`): a key to what the view draws, made from
// the view, so it never goes stale. Internal to the renderer: render_scene draws it and
// create_measure sizes it for the layout.

#include <string>
#include <utility>
#include <vector>

#include "diadraw/render/svg.hpp"

namespace dd {

/// The markers (arrowheads) a scene's lines draw with, as (id, `<marker>`), each id once.
using MarkerDefs = std::vector<std::pair<std::string, std::string>>;

/// render_scene for a legend's samples: no background, no item carries the class and id by which
/// hosts pick the diagram's elements, lines and decorations, and the markers its lines use are
/// added to `markers` for the diagram's one <defs>, which keeps every id in the document unique.
[[nodiscard]] std::string render_samples(const ResolvedView& view, const Geometry& geometry,
                                         const RenderOptions& options, MarkerDefs& markers);

/// The legend's size: as wide as its widest label needs, a row for each thing it lists.
[[nodiscard]] Size legend_size(const Decoration& legend, const ResolvedView& view, const Theme& theme,
                               const ShapeResolver& shapes, const KindResolver& kinds);

/// The legend drawn in `box`, in the view's theme: its frame and heading, then a row for each
/// element kind the view draws, each element kind and tag a style rule gives a look of its own,
/// each line kind and each line tag with a look, every sample drawn as the view draws that kind.
/// `options` are the view's; the samples carry no class or id a host would take for the
/// diagram's items, and the markers they use are added to `markers`.
[[nodiscard]] std::string legend_svg(const Decoration& legend, const Box& box, const ResolvedView& view,
                                     const RenderOptions& options, MarkerDefs& markers);

}  // namespace dd
