#pragma once

// What a draw.io drawing means as a flowchart: the kind of a shape from draw.io's Flowchart
// palette (Ecma-4 and ISO 5807's symbols), and the kind of a line from its arrowheads and its ends.
// The importer asks these and keeps the drawing's look as it was; the export asks whether the
// page it writes reads as a flowchart. The kinds are the `flowchart` library's, except the four
// flowchart words built into the DSL: process, decision, start and end.

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "drawio_style.hpp"

namespace dd::io::drawio_flowchart {

using drawio::Values;

/// One vertex of a page, as far as these rules look at it: views into the importer's cell.
struct Vertex {
  const std::vector<std::string>& names;  // bare style names (`rhombus`, `ellipse`)
  const Values& style;
  std::string_view label = {};     // plain text, lines split by '\n'; read only for a terminal
  int incoming = 0, outgoing = 0;  // flow lines attached to it, comment lines left out
};

/// Whether a vertex is a comment (draw.io's flowchart annotation), whose lines are not flows.
[[nodiscard]] bool is_comment(const Vertex& v);

/// What a vertex is to the flowchart's structure rather than a step: a loop limit (draw.io draws
/// a loop as a limit above its body and a flipped one below), or a connector, on-page (a circle,
/// or the circle the export writes, an ellipse of fixed aspect) or off-page (a pentagon).
enum class Mark { none, loop_begin, loop_end, on_page, off_page };
[[nodiscard]] Mark mark_of(const Vertex& v);

/// Whether a page draws a flowchart: it has a symbol only draw.io's Flowchart palette draws (an
/// `mxgraph.flowchart.*` stencil this file reads, manual input, internal storage, …), or a
/// decision diamond beside a data parallelogram, a predefined process or a preparation hexagon.
/// Only on such a page do the generic shapes (a parallelogram, a hexagon, a card) read as
/// symbols. Labels and line counts are not read.
[[nodiscard]] bool is_flowchart_page(std::span<const Vertex> vertices);
/// Whether a page has a symbol only draw.io's Flowchart palette draws (is_flowchart_page's first
/// rule): certain marks of a flowchart.
[[nodiscard]] bool has_flowchart_symbol(std::span<const Vertex> vertices);

/// A flowchart kind: `kind` without the library's alias (`data`, `sort`), and whether it is the
/// flowchart library's (`fc.data`) or a built-in kind (`start`, `decision`).
struct Kind {
  /// Always a view of a static table, so callers may keep it.
  std::string_view kind;
  bool library = false;
};

/// The kind a vertex draws, if it is a flowchart symbol. `flowchart_page` comes from
/// is_flowchart_page: off such a page only the `mxgraph.flowchart.*` stencils are read (the
/// importer asks only on a flowchart page).
/// A terminal is `start` when flow lines only leave it, `end` when they only arrive, else by its
/// label. Connectors, loop limits and draw.io's logic junctions (or, summing junction) and block
/// arrow are not read here.
[[nodiscard]] std::optional<Kind> vertex_kind(const Vertex& v, bool flowchart_page);

/// A line's flowchart library kind (without the alias) between steps of `source_kind` and
/// `target_kind` (as vertex_kind gave them, empty when none): `annotates` between a comment and
/// any other element (none between two comments), `transport` for a double arrowhead,
/// `deferred` for a dashed flow with an arrowhead between two steps. A plain flow line has no
/// kind. An `annotates` line runs from the comment: the importer turns one drawn the other way.
[[nodiscard]] std::optional<std::string_view> line_kind(const Values& style, std::string_view source_kind,
                                                        std::string_view target_kind);

/// draw.io's style text for a line turned end for end: each source-end key (`startArrow`, `exitX`,
/// …) and its target-end twin trade names, and the arrowheads draw.io draws by default are written
/// out, so the turned line looks as drawn.
[[nodiscard]] std::string reversed_line_style(std::string_view style);

}  // namespace dd::io::drawio_flowchart
