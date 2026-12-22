#pragma once

// What a draw.io drawing means in C4: the kind of a shape from draw.io's C4 palette, and the
// description and technology of a line. draw.io's C4 entries carry their meaning as data on the
// cell (`c4Type`, `c4Name`, `c4Technology`, `c4Description`, filled into the label through
// `%placeholders%`), so the import reads the data, not the drawing. The importer keeps the
// drawing's look as it was.

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/geometry.hpp"
#include "drawio_style.hpp"

namespace dd::io::drawio_c4 {

using drawio::Values;

/// What a C4 cell is. `kind` is a built-in kind (`person`, `system`, `container`, `component`,
/// `database`, `queue`, `group`) or, when `library` is set, a kind of the c4 library without its
/// alias (`browserapp`, `node`). Views into a static table, so callers may keep them.
struct Kind {
  std::string_view kind;
  bool library = false;
};

/// A C4 element read from a cell's data and style.
struct Element {
  Kind kind;
  std::optional<std::string> name;         // c4Name, when not empty
  std::vector<std::string> technologies;   // c4Technology: the classifier
  std::optional<std::string> description;  // c4Description
  std::optional<std::string> instances;    // a deployment node's count (`c4Instances`)
  bool external = false;                   // drawn as draw.io's external person or system
  bool boundary = false;                   // a scope boundary or a deployment node: holds what is inside its outline
  bool instance = false;                   // a container or system instance on a deployment page
  /// Whether the label says nothing the data does not (is_template). Only then is the text read
  /// from the data; a label typed by hand, or a template with text of its own, stays the label,
  /// and the data stays with it.
  bool templated = false;
  /// The keys of its data the model says (name, type, technology, description, a node's count, a
  /// system's or a container's boundary's application): when `templated`, the importer does not
  /// keep them as properties, and the export writes them again from the model.
  std::vector<std::string_view> reads;
};

/// Whether `label`, a cell's label before its placeholders were filled, says only what its `data`
/// says of `keys`: their `%placeholders%` or their values written out as whole words, the
/// palette's markup and brackets, and a count's `x`, with no text of its own. A label over a few
/// KiB is the cell's own.
[[nodiscard]] bool is_template(std::string_view label, const Values& data, std::span<const std::string_view> keys);

/// The element a vertex stands for, when its data has a `c4Type` this reads. `label` is its label
/// before its placeholders were filled. A diagram title (draw.io's title entries, a `text` cell)
/// is none: it stays the text it is.
[[nodiscard]] std::optional<Element> vertex_element(const std::vector<std::string>& names, const Values& style,
                                                    const Values& data, std::string_view label);

/// A C4 relationship read from a line's data: its description (the label) and technologies.
struct Line {
  std::optional<std::string> description;
  std::vector<std::string> technologies;
  std::vector<std::string_view> reads;  // the keys of its data the model says, as Element::reads
};

/// The relationship a line stands for, when its data says `c4Type=Relationship` and its label
/// (as for vertex_element) says only what the data says. A line labelled by hand stays as it is.
[[nodiscard]] std::optional<Line> line_of(const Values& data, std::string_view label);

/// A box on the page, in page coordinates, and whether it is a boundary (Element::boundary).
struct PageBox {
  Box box;
  bool boundary = false;
};

/// For each box, the index of the smallest boundary that holds it whole, or -1: draw.io draws a
/// boundary as an outline the boxes sit inside, not as their parent. A boundary may be inside
/// another; no box is inside itself, and of two boundaries of one size neither holds the other.
/// O(boxes × boundaries): a page with no boundary costs one pass.
[[nodiscard]] std::vector<int> enclosing(std::span<const PageBox> boxes);

/// What the export writes for a C4 element or line: draw.io's palette label, its `%placeholders%`
/// filled from `data` (`c4Name`, `c4Type`, …), so the cell stays editable in draw.io's C4 way.
struct Cell {
  std::string label;
  Values data;
};

/// The cell for an element of `kind`: a built-in kind, or a c4 library kind without its alias
/// (`node`), drawn round its children or not, external or not, drawn in `style`. Its type says
/// the element (`External Container`, a `Database` not drawn as a cylinder), but the look still
/// speaks on the next import: a cylinder reads as a database, draw.io's browser or phone as those
/// apps (which have no type of their own), and the grey fill as external. An enterprise's group
/// gets `Enterprise` as its application, which a caller with an application of the element's
/// own keeps. None for a kind draw.io's C4 entries do not draw.
[[nodiscard]] std::optional<Cell> vertex_cell(std::string_view kind, bool boundary, bool external, const Values& style,
                                              const std::string& name, std::span<const std::string> classifiers,
                                              const std::optional<std::string>& description,
                                              const std::optional<std::string>& instances);

/// The `c4Type` and `c4Application` to write in place of a cell's kept ones; none for a key to
/// leave out.
struct Kept {
  std::optional<std::string> type;
  std::optional<std::string> application;
};

/// The C4 data to write for a cell that kept its own label and its C4 data (`data`): none when it
/// goes as it came, because it never read as a C4 element (a diagram title, a type this does not
/// read) or still reads (vertex_element) as this element of `kind` (a built-in kind, or a c4
/// library kind without its alias when `library`; empty for any other kind), drawn round its
/// children or not, external or not. Otherwise its kind's type and application, both left out
/// for a kind with no C4 type (the cell is no longer C4's). Its other `c4*` data stays.
[[nodiscard]] std::optional<Kept> kept_change(std::string_view kind, bool library, bool boundary, bool external,
                                              const std::vector<std::string>& names, const Values& style,
                                              const Values& data);

/// Whether a style fills a cell as draw.io's external person or software system.
[[nodiscard]] bool is_external_fill(const Values& style);

/// The cell for a C4 line: its label is the description, its classifiers the technology.
[[nodiscard]] Cell line_cell(const std::optional<std::string>& label, std::span<const std::string> classifiers);

/// Whether a draw.io style text is one of the C4 palette's (they all say `metaEdit=1`). A key
/// starts the text or follows a `;`.
[[nodiscard]] bool is_palette_style(std::string_view style);

}  // namespace dd::io::drawio_c4
