#pragma once

// What a draw.io drawing means in UML: the uml library kind of a shape from draw.io's UML and
// UML 2.5 palettes, the class a stacked swimlane draws, and the kind of a line from its arrow ends
// and its «keyword». The importer asks these and keeps the drawing's look as it was.

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "drawio_style.hpp"

namespace dd::io::drawio_uml {

using drawio::value_of;
using drawio::Values;

/// One vertex of a page, as far as these rules look at it. `names` and `style` are never null.
struct Vertex {
    const std::vector<std::string>* names = nullptr; // bare style names (`ellipse`, `swimlane`)
    const Values* style = nullptr;
    std::string_view label; // plain text, lines split by '\n'; outlives the Vertex
    double width = 0, height = 0;
    int incoming = 0, outgoing = 0; // lines attached to it
    bool has_children = false;
    bool class_box = false; // a stacked swimlane read as a class (class_box gave one)
    int marked = 0; // lines that end at it in a socket or a hollow ball (interface_mark)
    int plain = 0; // solid lines at it with no arrowheads and no «keyword»
};

/// What kind of UML diagram a page draws, from the shapes on it. A page with none of draw.io's
/// UML shapes, class boxes or UML «keywords» is not UML, and its rectangles, ellipses, diamonds,
/// lists and pools keep their kinds.
struct Page {
    bool uml = false;
    bool state = false; // states, pseudostates or history marks
    bool activity = false; // actions, pins, signals, flow finals or partitions
    bool sequence = false; // lifelines
    bool use_case = false; // actors next to ellipses
    bool component = false; // «component» boxes or component shapes
};

/// The page's diagram from its vertices.
[[nodiscard]] Page page_of(const std::vector<Vertex>& vertices);

/// A uml kind (without the library's alias: `class`, `initial`), its classifier lines and the name
/// left when a leading «keyword» moved to a classifier.
struct Kind {
    std::string kind;
    std::vector<std::string> classifiers;
    std::optional<std::string> name;
};

/// The uml kind a vertex draws on a UML page, if any.
[[nodiscard]] std::optional<Kind> vertex_kind(const Vertex& v, const Page& page);

/// Whether a vertex that vertex_kind gives no kind may be a component's port with its name in it:
/// the small square a port is drawn as, with a label. It may as well be a numbered badge, so it is
/// a port only on the edge of a component.
[[nodiscard]] bool is_named_port_square(const Vertex& v, const Page& page);

/// Whether a uml kind is a port (one the library builds on `port`), drawn on the edge of the
/// element it belongs to: a component's port, a pin of an action, or a state's entry or exit point.
/// A component's is the built-in kind `port`; the others are the library's own.
[[nodiscard]] bool is_port(std::string_view kind);

/// The compartments a uml:component lists its interfaces in, and the rows that head them in its
/// class box: their names and titles in the uml library's manifest, which a test holds them to.
inline const library::MemberCompartments kInterfaceLists { "provided", "required", false };
inline constexpr std::string_view kProvidedHeading = "provided interfaces";
inline constexpr std::string_view kRequiredHeading = "required interfaces";

/// One row of a stacked class box: a text cell, or a divider line.
struct Row {
    std::string text;
    bool divider = false;
};

/// A class box: draw.io's stacked swimlane (`childLayout=stackLayout`) with text rows and divider
/// lines. Rows above the first divider are attributes, below it methods; without a divider a row
/// with a '(' is a method. The header's «keyword» picks the kind (interface, enumeration, …) and
/// stays a classifier, as the box shows it.
/// A box headed «component» whose first row is kProvidedHeading or kRequiredHeading is a component
/// that lists its interfaces, as the exporter writes one: `attributes` are the names it provides
/// and `methods` those it requires, each under its heading, at the top or after a divider.
struct ClassBox {
    Kind kind; // an italic header adds the classifier `abstract`
    std::vector<std::string> attributes;
    std::vector<std::string> methods;
    /// Whether the box is a class on any page: a «keyword» header, or a row written as UML writes a
    /// member (`+ id: UUID`, `place()`). A box that only has a divider or a `name: value` row is a
    /// class on a UML page, and may be a list on another.
    bool certain = false;
};

/// Whether a cell is drawn as draw.io's stacked list (a class box, or a list or kanban column):
/// a vertical swimlane with `childLayout=stackLayout`. A pool (`horizontal=0`) is not.
[[nodiscard]] bool is_class_box(const std::vector<std::string>& names, const Values& style);

/// The class a stacked list draws from its header, its rows and the header's draw.io fontStyle
/// bits (underlined is an object, italic an abstract class); nullopt when nothing says it is a
/// class: no divider, no «keyword» header and no row that reads as a member (a ':', '(' or '=').
/// See ClassBox::certain for the boxes that need a UML page.
[[nodiscard]] std::optional<ClassBox> class_box(
    std::string_view header, const std::vector<Row>& rows, int font_style);

/// What a line means: its uml kind, its «keyword» as a classifier (kept, as the line shows it), and
/// its label without the keyword. Diamonds and crossed ends are an association's ends, read with
/// the relationship ends; lines on a sequence page are messages, which stay lines.
struct Line {
    std::string kind;
    std::vector<std::string> classifiers;
    std::optional<std::string> label;
};

/// Whether `shape` is one of draw.io's interface shapes: a ball (`lollipop`), a socket
/// (`requiredInterface`) or a ball in a socket (`providedRequiredInterface`).
[[nodiscard]] bool is_interface_shape(std::string_view shape);

/// What the mark a line ends in says of an interface it ends at: a socket (`halfCircle`) that it
/// requires it, a hollow ball (`oval`) that it provides it. None for any other end.
[[nodiscard]] std::optional<std::string_view> interface_mark(const Values& style);

/// Whether a line's style says it has no arrowhead at either end. Without an `endArrow` draw.io
/// draws a classic one; without a `startArrow` none.
[[nodiscard]] bool has_no_heads(const Values& style);

/// The way a shape drawn facing east (a socket's back, a ball in a socket's socket) faces on the
/// page once its `direction` turns it and `flipH` / `flipV` mirror it: east, south, west or north.
/// A view of `style`'s own `direction` value when that is the answer.
[[nodiscard]] std::string_view facing(const Values& style);

/// Whether a plain line from `toward` (the other end's centre less the shape's) to a ball in a
/// socket that faces `facing` provides it: from the ball's side, the one the socket faces away
/// from. From the socket's side, or straight across, it requires it. The export marks a line
/// this would misread.
[[nodiscard]] bool reads_provides(std::string_view facing, double toward_x, double toward_y);

/// What a plain line between an element and one of draw.io's interface shapes says: `provides`
/// to a ball (`lollipop`), `requires` to a socket (`requiredInterface`), and to a ball in a
/// socket (`providedRequiredInterface`) by the side the element is on (reads_provides). `toward`
/// is the other end's centre less the shape's centre. None for any other shape.
[[nodiscard]] std::optional<std::string_view> interface_line(
    std::string_view shape, const Values& style, double toward_x, double toward_y);

/// The uml kind of a line between `source` and `target` (their uml kinds, empty when none).
[[nodiscard]] std::optional<Line> line_kind(const Values& style, std::string_view label,
    std::string_view source, std::string_view target, const Page& page);

/// A label's leading «keyword» (or `<<keyword>>`) split from the rest: {"include", "rest"}. An
/// unclosed or empty keyword is no keyword.
[[nodiscard]] std::pair<std::optional<std::string>, std::string> split_keyword(
    std::string_view label);

} // namespace dd::io::drawio_uml
