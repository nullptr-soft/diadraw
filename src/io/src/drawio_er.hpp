#pragma once

// What a draw.io drawing means in the er library: entities from draw.io's Entity Relation
// palette (tables, the stacked Entity and List, Chen's boxes), their attributes (table rows, text
// lines, Chen's ellipses), Chen's diamonds and associative entities, and the lines between them
// with the multiplicity at each end (crow's feet, Chen's 1, N and M). The importer asks these and
// keeps the drawing's look as it was.

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/model/model.hpp"
#include "drawio_style.hpp"

namespace dd::io::drawio_er {

using drawio::value_of;
using drawio::Values;

/// The trimmed lines of some labels, in order, without empty ones.
[[nodiscard]] std::vector<std::string> lines_of(const std::vector<std::string>& texts);

/// The multiplicity a crow's foot arrowhead says (`ERoneToMany` → `1..*`), or nullopt for any
/// other arrowhead.
[[nodiscard]] std::optional<std::string> arrow_multiplicity(std::string_view arrow);

/// Whether an end label reads as a multiplicity: `1`, `*`, `0..1`, `1..n`, as UML writes them;
/// with `chen`, also Chen's `N` and `M` and a structural constraint (`(1,1)`, `(4,N)`).
[[nodiscard]] bool is_multiplicity(std::string_view text, bool chen = false);

/// A multiplicity as a range. Chen's `(1,1)` is `1`, `(0,1)` is `0..1` and `(4,N)` is `4..*`;
/// `1..N` is `1..*`, and the blanks of `2 .. 5` go. A single bound (`1`, Chen's ratio `N`) and any
/// other text stay as written.
[[nodiscard]] std::string range_of(std::string_view text);

/// range_of the other way: a multiplicity as Chen's (min,max) pair, as the draw.io export writes
/// the end a line kind's `participationEnd` names. `1` → `(1,1)`, `1..*` → `(1,N)`, `2..5` →
/// `(2,5)`, and any many alone (`*`, `n`, `N`, `M`) → `(0,N)`, which comes back as `0..*`. Nullopt
/// for text that is no multiplicity.
[[nodiscard]] std::optional<std::string> pair_of(std::string_view text);

/// A multiplicity's least bound: `1..*` → 1, `(4,N)` → 4; a many alone (`*`, `N`), or text that is
/// no multiplicity, 0.
[[nodiscard]] int least_of(std::string_view text);

/// The facts a table row's key column says: `PK` key, `FK`/`FK1` foreign, `AK1` alternate (every
/// alternate key, `AK1, AK2`), and combinations such as `PK,FK1`. Unknown marks say nothing.
[[nodiscard]] Facts key_facts(std::string_view marks);

/// Whether a key column's mark (one of key_marks) is a foreign key: `FK`, `FK1`, in either case.
[[nodiscard]] bool is_foreign_mark(std::string_view mark);

/// The marks a row's key column text holds, as written and trimmed: `PK, FK1` holds `PK` and
/// `FK1` (commas, spaces, semicolons and slashes part them). The views point into `marks`, which
/// must outlive them: never pass a temporary.
[[nodiscard]] std::vector<std::string_view> key_marks(std::string_view marks);

/// The facts a Chen attribute's ellipse says: underlined (fontStyle 4) a key, with a dotted
/// underline too (fontStyle 20) a weak entity's partial key, dashed derived, a double ellipse
/// multivalued.
[[nodiscard]] Facts ellipse_facts(const std::vector<std::string>& names, const Values& style);

/// The attribute names in a stacked Entity's text: one per line, without UML's leading `+`.
[[nodiscard]] std::vector<std::string> attribute_lines(std::string_view text);

/// One vertex of a page, as these rules look at it. The pointers and views outlive the call.
struct Vertex {
    std::string_view id;
    /// The vertex it sits in, if any (not a layer).
    std::optional<std::string_view> parent;
    const std::vector<std::string>* names = nullptr;
    const Values* style = nullptr;
    std::string_view label; // plain text, lines split by '\n'
    double x = 0, width = 0;
    /// Its top and height in its parent, which tell a specialization circle's supertype (above it)
    /// from its subtypes.
    double y = 0, height = 0;
};

/// One line of a page, attached at both ends, with the labels at each of its ends.
struct Line {
    std::string_view id;
    std::string_view source, target;
    const Values* style = nullptr;
    const std::vector<std::string>* source_labels = nullptr;
    const std::vector<std::string>* target_labels = nullptr;
    /// Its own label, plain text: a specialization's discriminator on its supertype's line.
    std::string_view label;
};

/// Whether `names` and `style` draw a vertex that only an entity relation diagram uses: a weak
/// entity, an associative entity, an identifying relationship, the stacked Entity, a shape of
/// draw.io's `mxgraph.er` set. A table alone is not one: kanban boards and T-charts are tables
/// too. Nor is a double or underlined ellipse, which flowcharts draw too: is_er_page reads one by
/// its lines.
[[nodiscard]] bool is_er_vertex(const std::vector<std::string>& names, const Values& style);
/// Whether a line has a crow's foot at either end.
[[nodiscard]] bool is_er_line(const Values& style);
/// Whether a vertex may make its page an entity relation page, so that the page is worth reading
/// closer (is_er_page): is_er_vertex, a table, a double or underlined ellipse, or an ellipse
/// marked as EER's specialization circle (`label`: `d`, `o`, `U` or `∪`).
[[nodiscard]] bool may_be_er(
    const std::vector<std::string>& names, const Values& style, std::string_view label);

/// Whether a page draws an entity relation diagram: it has a vertex only those use, a crow's foot,
/// a table whose rows have a key column marked `PK`, `FK` or `AK`, or a double or underlined
/// ellipse tied as Chen's attribute (plain lines, one to a labelled box or a diamond, the others to
/// ellipses).
/// It is one too when it has EER's specialization circle: an ellipse marked `d`, `o`, `U` or `∪`
/// whose plain (or double) lines end on labelled boxes, one above it and one or more below (a
/// union: two or more above and one below).
/// A double diamond is one only on a page with no symbol only flowcharts draw
/// (`flowchart_symbols`): beside a terminator or a manual input, it is a flowchart's decision drawn
/// double.
[[nodiscard]] bool is_er_page(const std::vector<Vertex>& vertices, const std::vector<Line>& lines,
    bool flowchart_symbols = false);

/// A vertex read as an er kind.
struct Shape {
    std::string kind; // without the library's alias: `entity`, `attribute`, …
    /// The name, when it is not the vertex's label (a table row's name cell, a line without its
    /// `+`).
    std::optional<std::string> name;
    /// The vertex an attribute belongs to, when it is not the one it sits in (a Chen ellipse).
    std::optional<std::string> owner;
    std::vector<std::string> classifiers;
    Facts facts;
    /// A table row's key column: its text and width, and its name cell's width, draw.io's look of
    /// the row (the text says more than the facts when it numbers them: `FK1`, `FK2`).
    std::optional<std::string> key;
    double key_width = 0, name_width = 0;
    /// A table row's name cell's fontStyle (an underlined key).
    std::optional<std::string> font_style;
    /// Whether it is a table row (`shape=tableRow`), with a key column or not.
    bool row = false;
    /// Barker's subtype drawn inside its supertype (`mxgraph.er.anchor`'s box): the supertype's
    /// vertex. It is an entity beside its supertype, with an er:subtype line to it, as the model
    /// says it; Barker's notation draws it inside again.
    std::optional<std::string> supertype;
    /// Barker's supertype, named by the anchor inside it: its subtypes leave it in the model, so it
    /// holds nothing to centre its name over.
    bool named_by_anchor = false;
    /// A category set's stem's entity (its supertype; a union's subtype), which names the set and
    /// is added before it.
    std::optional<std::string> stem;
};

/// An attribute from one line of a stacked Entity's text cell, which has no cell of its own.
struct TextAttribute {
    std::string key; // the text cell's id and the line's number: `cell#2`
    std::string name;
};

/// What an er line says.
struct LineReading {
    std::string kind; // `relates`, `participates` or `subtype`
    /// Whether the line runs the other way: an er:participates line runs from the entity.
    bool reverse = false;
    /// Its ends, after `reverse`.
    RelationshipEnd source_end, target_end;
    /// End labels that are neither a multiplicity nor a role, for the line's label.
    std::vector<std::string> rest;
    /// Labels at an er:participates line's relationship end that are no multiplicity, read as the
    /// entity end's role or put in the line's label: the import notes them.
    int moved = 0;
    /// A solid line that the kind would draw dashed; the drawing's look keeps it solid.
    bool solid = false;
    /// Whether an end is an attribute, which its table draws as a row: the line leaves the table
    /// from that row, and draw.io's route for it is not kept.
    bool row_end = false;
    /// An er:subtype line of a specialization circle: it runs from the subtype to the supertype
    /// (these vertices, not the drawn line's ends, one of which is the circle) and is `in` the
    /// category set the circle is (`in`, the circle's vertex).
    std::optional<std::string> source, target, in;
    /// EER's subset marks (is_subset_mark) among the labels at its ends, which say only that it is
    /// a subtype line: not in `rest`. The line's own label, when it is one, is the importer's to
    /// drop.
    int subset_marks = 0;
};

/// Whether a line's label is EER's subset mark (`⊂` or `⊃`, on a subtype's line to its
/// specialization circle), which says only that the line is a subtype's.
[[nodiscard]] bool is_subset_mark(std::string_view label);

/// What the er rules read on an entity relation page.
struct Reading {
    /// Vertices read as er kinds, by id.
    std::map<std::string, Shape, std::less<>> shapes;
    /// Vertices that become no element of their own (a row's cells, an Entity's text cell): the
    /// vertex a line attached to one ends on.
    std::map<std::string, std::string, std::less<>> absorbed;
    /// Attributes from text lines, by the entity's vertex, in the order of its lines.
    std::map<std::string, std::vector<TextAttribute>, std::less<>> text_attributes;
    /// Lines read as er relationships, by their index in the lines read (ids may repeat).
    std::map<std::size_t, LineReading> lines;
    /// Lines that are an attribute's tie to its owner, which its nesting says: no relationship.
    std::map<std::size_t, std::string> ties; // line index → the attribute
    /// Lines that a category set draws as its stem (a specialization circle's line to its
    /// supertype, a union's to its subtype): no relationship. Line index → the circle's vertex.
    std::map<std::size_t, std::string> stems;
    /// The order to add every vertex in, by id: after its owner, or the vertex it sits in. Lower
    /// first.
    std::map<std::string, int, std::less<>> ranks;
    /// The er library's notation the page is drawn in, when it says so clearly (docs/decisions/
    /// a-drawio-er-page-is-imported-in-its-notation.md): `chen` or `barker`; none for crow's feet,
    /// the library's own drawing, or a page of both.
    std::optional<std::string> notation;

    /// The vertex a line attached to `id` ends on: `id`, or the one that absorbed it.
    [[nodiscard]] std::string_view end_of(std::string_view id) const;
};

/// The er reading of an entity relation page (is_er_page): tables, stacked lists, Chen's labelled
/// boxes with lines, diamonds, associative entities and ellipses tied to one owner, and the lines
/// between them.
[[nodiscard]] Reading read_page(
    const std::vector<Vertex>& vertices, const std::vector<Line>& lines);

/// read_page on an entity relation page (is_er_page), or nullopt; the page's tree is built once.
[[nodiscard]] std::optional<Reading> read_er_page(
    const std::vector<Vertex>& vertices, const std::vector<Line>& lines);

} // namespace dd::io::drawio_er
