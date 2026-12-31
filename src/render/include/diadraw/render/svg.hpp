#pragma once

// SVG rendering, a port of packages/render/src (index.ts and shapes.ts). The output is byte for
// byte what the TypeScript renderer writes for the same view and geometry.

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text_metrics.hpp"
#include "diadraw/layout/types.hpp"
#include "diadraw/model/views.hpp"

namespace dd {

struct NodeStyle {
    std::string fill;
    std::string stroke;
    std::string text;
};

struct Theme {
    /// The name `theme …` picks it by.
    std::string name;
    std::string background;
    std::string font_family;
    double font_size = 13;
    double small_font_size = 11;
    std::string boundary;
    std::string boundary_text;
    /// Its style rules, the lowest layer of a drawing's look, in order: `style *`, `style person`,
    /// `style tag "external"`, `style relationship`, `style note` (the note decorations), ….
    std::vector<StyleRule> rules;
    /// Worked out from `rules` by finish_theme: the look of an element no rule but `*` reaches, of
    /// a note, and the line and label colour of a relationship no rule but `relationship` reaches.
    NodeStyle base;
    NodeStyle note;
    std::string edge;
    std::string edge_text;
    /// Fill of hollow arrowheads and sequence activations.
    std::string surface = "#ffffff";
    /// Fill behind a sequence divider's label.
    std::string divider_fill = "#eeeeee";
    /// Labels drawn outside a shape (under library icons).
    std::string label_text = "#1f2937";
};

/// The furthest a negative `spacingTop`, `spacingLeft`, … moves a label that is off a corner of its
/// shape.
constexpr double kMaxOutdent = 10000;

/// The built-in light theme, which others start from.
const Theme& default_theme();
/// A built-in theme by name (`default`, `dark`, `mono`, `ocean`, …), or null.
const Theme* find_theme(std::string_view name);
/// The built-in themes' names, `default` first.
std::vector<std::string> theme_names();
/// Keys a theme declaration sets besides its style rules (`background`, `fontFamily`, `boundary`,
/// …).
const std::vector<std::string>& theme_keys();
/// Works out `base`, `note`, `edge` and `edge_text` from `t.rules`; resolve_theme and the built-in
/// themes do it already, and a host that changes a theme's rules calls it again.
void finish_theme(Theme& t);

/// A predefined style: the look a theme gives a tag on its own (`style tag "blue" { … }`, and
/// `style relationship tag "blue"` for lines), which the inspectors offer as swatches. Its rules
/// take the tag step of the document's rules: over the kind's look and the document's `*` and
/// kind blocks, under its tag blocks. Every tag rule of the theme but `external`'s (its
/// kind-and-tag rules too) comes at that step, in the theme's own order; its other rules,
/// `external`'s among them, stay in the theme's layer, under everything the document says.
struct TagLook {
    std::string tag;
    /// The keys its rules give an element, and a line; either may be empty.
    Style element;
    Style line;
};
/// The theme's predefined styles, in the order its rules first name their tags: the built-in
/// colour tags (`grey`, `red`, `orange`, `yellow`, `green`, `teal`, `blue`, `purple`, `pink`)
/// and the tags a declared or library theme adds. Not `external`, which the themes colour but
/// which says what an element is.
std::vector<TagLook> tag_looks(const Theme& t);
/// Whether a theme's rule takes the tag step of the document's order: a tag rule, not for
/// `external`.
[[nodiscard]] bool takes_tag_step(const StyleRule& rule);
/// Whether a theme's rule is one of its predefined styles: one that takes the tag step, without
/// a kind.
[[nodiscard]] bool is_predefined_style(const StyleRule& rule);

/// Library themes by `alias:name`; hosts resolve them through the libraries a document uses.
using ThemeResolver = std::function<std::optional<ThemeDef>(const std::string&)>;

/// A theme by name: one of `declared`, a library theme (`alias:name`) or a built-in, with its
/// `extends` chain applied. Null when the name (or a theme it extends) is unknown.
std::optional<Theme> resolve_theme(std::string_view name, const std::vector<ThemeDef>& declared,
    const ThemeResolver& library = { });
/// The theme a resolved view asks for (its own, else the document's); the default theme when it
/// asks for none or for one that does not resolve.
Theme theme_for(const ResolvedView& view, const ThemeResolver& library = { });

/// A library shape (`shape aws:lambda`) as the renderer draws it: SVG markup in a view box, or a
/// base shape. Hosts resolve references through the libraries a document uses.
struct ShapeArt {
    std::optional<std::string> body;
    std::optional<std::string> view_box;
    std::optional<std::string> base;
    std::optional<double> width;
    std::optional<double> height;
    /// `inside`: the drawing fills the node and the label sits in it (BPMN tasks); default below.
    bool label_inside = false;
    /// Placeholder colours in `body` that take the element's fill and stroke colours.
    std::vector<std::string> fill_colors;
    std::vector<std::string> stroke_colors;
};

using ShapeResolver = std::function<std::optional<ShapeArt>(const std::string&)>;

/// One layer of a kind's drawing (see KindDrawing): a part of the library, drawn when the
/// element's facts say so.
struct DrawingLayer {
    /// The part's drawing, by fact value when its name has a `{fact}` in it (`marker_{trigger}`):
    /// `timer` → the `marker_timer` part. A value with no part draws nothing (`trigger none`).
    /// For a name without a fact, the one entry has an empty key.
    std::vector<std::pair<std::string, std::string>> bodies;
    /// The fact its name takes a value from; empty when it takes none.
    std::string fact;
    /// Facts that must have these values for the layer to be drawn (all of them), as written in
    /// the manifest's `if`: `interrupting` → `false`.
    std::vector<std::pair<std::string, std::vector<std::string>>> when;
    /// Style keys that leave the layer out when the element's style has these values (`marker 0`
    /// leaves out an exclusive gateway's X).
    std::vector<std::pair<std::string, std::string>> unless_style;
    /// Placed in the drawing's row of markers, centred on (0, 0) in its view box.
    bool row = false;
};

/// A kind's notation composed from its library's parts by its elements' facts: an event's ring by
/// its kind and `interrupting`, its marker by `trigger`, an activity's markers by `loop` and
/// `compensation`. The layers share one view box, `0 0 width height`.
struct KindDrawing {
    double width = 48;
    double height = 48;
    bool label_inside = false;
    /// Where the row's layers go, left to right, centred on (row_x, row_y), `row_step` apart.
    double row_x = 0;
    double row_y = 0;
    double row_step = 16;
    std::vector<DrawingLayer> layers;
    /// The default of each fact the kind declares or is built on, for an element that does not say.
    std::vector<std::pair<std::string, std::string>> defaults;
};

/// A fact's value as an element states it (`trigger timer` → `timer`), or nullopt.
using FactLookup = std::function<std::optional<std::string>(std::string_view)>;
/// A kind's drawing for one element: the layers its facts (`fact`, else the drawing's defaults)
/// and its style select, in one view box, with the row of markers centred. The art a library
/// shape would give, for library_node to draw.
ShapeArt draw_kind(const KindDrawing& drawing, const FactLookup& fact, const Style& style);
/// A kind's drawing as layout sizes it: its box, label position and a placeholder body, without
/// composing its parts (draw_kind).
ShapeArt drawing_frame(const KindDrawing& drawing);

/// One compartment a library kind declares (its manifest's `compartments`).
struct KindCompartment {
    /// The word that adds a line to it: `attribute`.
    std::string name;
    /// A heading drawn at its top, such as a use case's `extension points`.
    std::optional<std::string> title;
    /// Drawn even with no lines, as a UML class's attribute compartment is.
    bool keep_empty = false;
    /// Drawn as a dashed box over the top right corner, as a UML template's parameters are.
    bool corner = false;
    bool operator==(const KindCompartment&) const = default;
};

/// A compartment as an element's box draws it. Its name and title are the kind's own strings.
struct DrawnCompartment {
    std::string_view name;
    std::string_view title; ///< empty for none
    bool keep_empty = false;
    bool corner = false;
};

/// The compartments of a library kind with those the document's kinds built on it declare over them
/// (Element::kind_compartments, each name once): one it has keeps its place and takes the options
/// they give, and the others follow. One goes in the corner, the first; another is drawn under the
/// name. The result points into both lists.
[[nodiscard]] std::vector<DrawnCompartment> drawn_compartments(
    std::span<const KindCompartment> library, std::span<const CompartmentDef> declared);
/// Those of them that concern `element`: the library kind's, the declared ones it has lines in and
/// those drawn without any. An element costs what it draws, not what its kinds declare.
/// The result points into `library` and the element's kind_compartments.
[[nodiscard]] std::vector<DrawnCompartment> drawn_compartments(
    std::span<const KindCompartment> library, const Element& element);

/// An element kind a library adds (`x = alias:kind`): how its elements look unless they say
/// otherwise. Hosts resolve kinds through the libraries a document uses, like shapes.
struct KindArt {
    /// What its elements draw as when they have no `shape`: a library shape (`alias:id`) or a base
    /// shape (`hexagon`).
    std::optional<std::string> shape;
    /// Colours in place of the theme's default node style; unset ones keep the default.
    std::optional<std::string> fill;
    std::optional<std::string> stroke;
    std::optional<std::string> text;
    /// Shown in brackets on the boundary of an element that has children, as C4 kinds are.
    std::optional<std::string> stereotype;
    /// The kind its elements are built on, when the art is a library shape that names one
    /// (`bpmn:user_task` is a `task`) or a kind whose manifest names one (`fc:tape` is built on
    /// `fc:data`): they take the theme's colours and the stereotype of that kind.
    std::optional<std::string> base;
    std::string label;
    /// Style keys its elements draw with under their style blocks (`fontStyle 0` on a UML
    /// interface's name, `strokeWidth 4` on a final node's ring).
    Style style;
    /// The kind as its library names it, whatever alias the document gives the library: `uml:class`
    /// after `import "uml" as u`. The renderer and the exporters draw a notation by this name.
    std::string notation;
    /// The base shape layout clips edges to and exporters draw, when `shape` is a library shape
    /// only the renderer draws: a BPMN task's `rounded`, an event's `ellipse`.
    std::optional<std::string> outline;
    /// The size its elements are drawn at when the view sets none: a UML lollipop's 24 × 24.
    std::optional<double> width;
    std::optional<double> height;
    /// Its elements draw no name unless one is written: a UML initial node's dot, a fork's bar.
    bool hide_name = false;
    /// Its elements draw `label` as a second line under their name (`kindLabel`), before their
    /// classifiers: a Google Cloud product's "Cloud SQL" under "Orders". See kind_label.hpp.
    bool kind_label = false;
    /// Its children are its definition (`closed: true`), drawn only in a view of the element: a
    /// flowchart's predefined process. Elsewhere it is drawn closed, as its own shape.
    bool closed = false;
    /// Whether its elements can contain others, when the kind itself says (`canContain`); nothing
    /// when it leaves it to the kind it is built on (dd::can_contain).
    std::optional<bool> can_contain;
    /// The compartments its elements draw under their name, in order (a UML class's attributes,
    /// then its operations).
    std::vector<KindCompartment> compartments;
    /// What a row of this kind (base shape `row`, an ER attribute) shows in its marks column for a
    /// fact it states: `PK` for `key true`; a fact written with a text (`alternate "AK1"`), or a
    /// mark without a text, shows the fact's value.
    struct Mark {
        std::string fact;
        std::string text;
        bool operator==(const Mark&) const = default;
    };
    std::vector<Mark> marks;
    /// Element style keys a fact adds to the kind's look when an element states it and it is not
    /// `false`, under the style blocks: `key` underlines an attribute's name.
    std::vector<std::pair<std::string, Style>> fact_styles;
    /// Its elements are drawn outside their parent, joined to it by a line (`attached`): Chen's
    /// attribute ovals round their entity.
    bool attached = false;
    /// Its elements are not drawn (`hidden`): Barker's category sets, whose subtypes nest instead.
    bool hidden = false;
    /// Its elements are drawn as rows in the elements that lines go to them from (`listed`), each
    /// in the compartment its line's kind says (LineNotation::row): the interfaces a component
    /// provides and requires.
    bool listed = false;
    /// A table kind's key area (`keyArea`): the rows stating this fact come first, above a line,
    /// as IDEF1X draws an entity's primary key.
    std::optional<std::string> key_area;
    /// Only built on, never declared: `bpmn:event`, which `bpmn:start` and the other events are
    /// built on, so `style bpmn:event { … }` reaches them all.
    bool abstract = false;
    /// Its elements sit on the edge of another element (`on review`): `bpmn:boundary`.
    bool sits_on = false;
    /// Its notation, drawn from the library's parts by its elements' facts (draw_kind); unset for a
    /// kind drawn by `shape`.
    /// Shared: a KindArt is copied for every element that looks its kind up.
    std::shared_ptr<const KindDrawing> drawing;
};

using KindResolver = std::function<std::optional<KindArt>(const std::string&)>;
/// The facts a library kind declares, its own and those of the kinds it is built on, nearest
/// first (LibrarySet::kind_facts); empty for a kind that declares none.
using KindFactsResolver = std::function<std::vector<FactSpec>(const std::string&)>;

/// What a row's marks column shows for `facts`: each of `marks` whose fact holds, as its text
/// (`PK` for `key true`) or, for a fact written with a text or a mark without one, the fact's
/// value (`AK1`), each once and joined by commas (`PK,FK`). The SVG's tables and the draw.io
/// export's key column both write this.
[[nodiscard]] std::string marks_text(const Facts& facts, std::span<const KindArt::Mark> marks);

/// A library's notation (`notation er:chen` in a view): how it draws the library's kinds. Its
/// resolvers answer for every library kind, the library's own drawing where the notation has none.
struct NotationArt {
    KindResolver kinds;
    RelationshipKindResolver relationships;
    /// What a relationship kind draws from its ends and facts (an ER line's crow's feet); the ends
    /// it presets are the relationship kind's own, whatever the notation.
    LineNotationResolver line_notations;
    /// Whether its drawing changes which elements and lines a view draws, or where, or gives them
    /// facts (`attached`, `hidden`, `listed`, `keyArea`, `node`, `nest`, or a look for a fact a
    /// relationship kind's `targetFacts` gives): see draw_in_notation.
    bool redraws = false;
};

using NotationResolver = std::function<std::optional<NotationArt>(const std::string&)>;

/// What a document's libraries give the renderer: shapes, element kinds, themes and relationship
/// kinds.
struct LibraryArt {
    LibraryArt() = default;
    // A shape resolver alone converts.
    // NOLINTNEXTLINE(google-explicit-constructor)
    LibraryArt(ShapeResolver shapes_in, KindResolver kinds_in = { }, ThemeResolver themes_in = { },
        RelationshipKindResolver relationships_in = { },
        RelationshipEndsResolver relationship_ends_in = { },
        LineNotationResolver line_notations_in = { })
        : shapes(std::move(shapes_in))
        , kinds(std::move(kinds_in))
        , themes(std::move(themes_in))
        , relationships(std::move(relationships_in))
        , relationship_ends(std::move(relationship_ends_in))
        , line_notations(std::move(line_notations_in))
    {
    }
    ShapeResolver shapes;
    KindResolver kinds;
    ThemeResolver themes;
    RelationshipKindResolver relationships;
    /// The libraries' notations, by `alias:name`.
    NotationResolver notations;
    /// The ends a library's relationship kinds preset (`uml:composes`'s composite source).
    RelationshipEndsResolver relationship_ends;
    /// What a library's relationship kinds draw from ends and facts (`er:relates`'s crow's feet).
    LineNotationResolver line_notations;
    /// The facts a library's kinds declare, with their defaults (a category set's `overlap`).
    KindFactsResolver kind_facts;
    /// The line kinds a line drawn on the canvas between kinds of elements becomes (`connects`).
    std::vector<LineConnection> line_connections;
};

/// The art a view draws with: `art` with its kinds drawn the way the view's `notation` says, when
/// it names a notation `art` has; else `art` as it is.
[[nodiscard]] LibraryArt notation_art(
    const LibraryArt& art, const std::optional<std::string>& notation);

/// What the view's notation changes about the elements and lines it draws, from `art` (its
/// notation_art): a line kind drawn as a node between its ends (`node`, Chen's diamond), an element
/// kind drawn outside its parent and joined to it by a line (`attached`, Chen's attribute ovals),
/// a line's source drawn inside its target and the line not drawn (`nest`, Barker's subtypes), a
/// kind left out (`hidden`), an element and the lines to it drawn as rows in the elements they come
/// from (`listed` and `row`, a component's interfaces), the rows of a table's key area first
/// (`keyArea`), and a fact a line gives its target (`targetFacts`: an identifying line's weak
/// entity). What it adds has ids and
/// kinds for which drawn_only() holds. Nothing changes for a view without a notation, or with one
/// that does not draw in these ways (notation_redraws). Hosts call it after resolving the view,
/// before layout and rendering.
///
/// In every view, with a notation or without one, it draws a name once (draw_names_once).
void draw_in_notation(ResolvedView& view, const LibraryArt& art);

/// The names that lines draw beside elements that write them too: a component's `provided
/// "IOrders"` where its `uml:provides` line goes to the ball named IOrders.
class DrawnNames {
public:
    /// A line from `source` (or from its port) to `target`, whose kind names its target in
    /// `compartment` (LineNotation::row).
    void add(const Element& source, std::string_view compartment, const Element& target);
    [[nodiscard]] bool empty() const { return names_.empty(); }
    /// The compartments of `e` without those names, or nothing when it writes none of them. One
    /// left without lines is left out.
    [[nodiscard]] std::optional<std::vector<Compartment>> without(const Element& e) const;

private:
    using Names = std::set<std::string, std::less<>>;
    /// By the element's id, then the compartment.
    std::map<std::string, std::map<std::string, Names, std::less<>>, std::less<>> names_;
};

/// Takes out of each compartment of the view's elements the names its own lines draw (DrawnNames),
/// so an interface that is written and joined by a line is drawn once. A scenario's view is left as
/// it is.
void draw_names_once(ResolvedView& view, const LineNotationResolver& line_notations);

/// Whether `id` names an element or line draw_in_notation added (it starts with `~`, which no
/// document can write): the canvas cannot move, edit or select it as part of the model.
[[nodiscard]] bool drawn_only(std::string_view id);

/// Whether the view's notation (`notation` in `art`) draws in draw_in_notation's ways
/// (NotationArt:: redraws). The draw.io export, which writes the model's elements and lines, then
/// writes the library's own drawing.
[[nodiscard]] bool notation_redraws(
    const LibraryArt& art, const std::optional<std::string>& notation);

struct RenderOptions {
    const Theme* theme = nullptr; ///< theme_for(view) when null
    /// Padding around the diagram, in px.
    double padding = 20;
    /// Library shapes; references it does not resolve draw as the element kind's shape.
    ShapeResolver shapes;
    /// Library kinds; kinds it does not resolve draw like unknown kinds (a box in default colours).
    KindResolver kinds;
    /// Library themes (`theme alias:name`).
    ThemeResolver themes;
    /// Library relationship kinds (`-[alias:kind]->`); kinds it does not resolve draw plain lines.
    RelationshipKindResolver relationships;
    /// The ends library relationship kinds preset; without it, a line's ends are what it says.
    RelationshipEndsResolver relationship_ends;
    /// What library relationship kinds draw from ends and facts; without it, multiplicities are
    /// text.
    LineNotationResolver line_notations;
    /// The facts library kinds declare; without it, a category set draws no marks its facts give.
    KindFactsResolver kind_facts;
};

/// A relationship line drawn with `style` straight across a `width` × `height` box, ends and
/// all, as render_svg draws it: a picker's preview of an arrowhead or a dash pattern. The line runs
/// from 4 to `width` − 4, so the box should be wider than 8.
std::string line_sample_svg(
    const Style& style, double width, double height, const Theme& theme = default_theme());

/// The kind a relationship's kind comes down to (through the declared `kinds`), as its library
/// names it whatever the alias `libraries` give it: `uml:imports`. Empty without a kind.
std::string relationship_notation(const Relationship& r, const std::vector<KindDef>& kinds,
    const std::optional<std::vector<LibraryUse>>& libraries);

/// A relationship's classifiers on one line, as they are drawn on its line, under its label or in
/// its place: in angle quotes when its kind is a UML one (`notation`, from relationship_notation),
/// after the kind's keyword if it has one (`«deploy, secure»` on a `uml:deploys`), and `[HTTPS]`
/// otherwise. Nullopt when there is nothing to write.
std::optional<std::string> relationship_classifier_line(
    const Relationship& r, std::string_view notation);
/// The same, with the notation worked out from the document's kinds and libraries.
std::optional<std::string> relationship_classifier_line(const Relationship& r,
    const std::vector<KindDef>& kinds, const std::optional<std::vector<LibraryUse>>& libraries);

/// The base shape drawn for a `shape` value and element kind.
std::string base_shape(const std::optional<std::string>& shape, const std::string& kind);
/// The look an element's kind gives it, under its style blocks: its library kind's style (a UML
/// interface's plain name), then the style of each declared kind it comes from (an element from a
/// resolved view, see apply_declared_kind), the kind's own over its base's.
Style kind_style(
    const std::vector<KindDef>& kinds, const Element& element, const KindResolver& library = { });
/// The same, with the element's library kind already looked up (library_kind).
Style kind_style(const std::vector<KindDef>& kinds, const Element& element,
    const std::optional<KindArt>& library);
/// The library kind an element is (`uml:class`, `b.task`), or nothing for other kinds. Callers
/// look it up once and pass it to with_kind, notation_of and outline_of.
std::optional<KindArt> library_kind(const Element& element, const KindResolver& library);
/// Whether an element's name is drawn: not when its library kind hides names (a UML initial
/// node, a fork) and the element was given no name, which leaves the last part of its id.
bool shows_name(const Element& element, const KindArt* kind);
/// What each library kind is built on (its KindArt::base), for kind_lineage: `bpmn:task` for
/// `bpmn:user_task`. Empty without a resolver.
KindBaseResolver kind_bases(const KindResolver& library);
/// The kind an element's notation is drawn by: its library kind as the library names it
/// (`uml:class`, see KindArt::notation), else the kind as written.
const std::string& notation_of(const Element& element, const std::optional<KindArt>& kind);
const std::string& notation_of(const Element&, std::optional<KindArt>&&) = delete; // would dangle
/// The same, looking the element's kind up in the libraries.
std::string notation_of(const Element& element, const KindResolver& library);
/// Whether `element` is drawn with a body apart from its header or tab, which its `bodyFill`
/// colours: a frame, a swimlane, or, when it `holds` others, a UML kind drawn as a container (a
/// package's folder, a node's or a state's box) or an element of any kind with compartment lines,
/// drawn as a frame headed by them. `element` is as resolve_view gives it: with the
/// shape its style blocks give it and its declared kind applied (its library kind is looked up
/// here); `declared_kinds` are the document's.
bool takes_body_fill(const Element& element, bool holds, const std::vector<KindDef>& declared_kinds,
    const KindResolver& library);
/// Whether `element` draws its compartment lines once it has some: always, unless it `holds` others
/// and is drawn as a table, a frame, a lane or a loop, or with a look of its own. (A row of a table
/// draws none, which this cannot tell.) `element` and `declared_kinds` are as for takes_body_fill.
[[nodiscard]] bool shows_compartment_lines(const Element& element, bool holds,
    const std::vector<KindDef>& declared_kinds, const KindResolver& library);
/// The base shape an element's outline is, for edge clipping and exporters: its base shape, or for
/// a library shape the outline of the kind it draws (`bpmn:start_event` is an `ellipse`).
/// `element` is as written; `kind` is its library_kind, or nothing when the caller has not looked
/// it up (it then is, only if the element's own library shape names no kind).
std::string outline_of(
    const Element& element, const std::optional<KindArt>& kind, const KindResolver& library);
/// The built-in element kinds (`person`, `system`, `container`, …), in the reference's order.
/// `note` is not one: a note belongs to a view. It stays a base a kind can be built on (UML's
/// comment), which kind_shape knows, and the theme's `style note` colours notes and those kinds.
const std::vector<std::string>& builtin_kinds();
/// The base shape a built-in kind draws when it sets no `shape`; nullopt for any other kind.
std::optional<std::string> kind_shape(std::string_view kind);
/// Whether `name` is a base shape (`rect`, `cylinder`, …).
bool is_base_shape(std::string_view name);
/// The base shapes, in the reference's order.
const std::vector<std::string>& base_shapes();
/// The style keys DiaDraw reads on relationships (an element's are `element_style_keys`, in the
/// model). Other keys are kept, so draw.io styles pass through.
const std::vector<std::string>& relationship_style_keys();
/// The keys a note's, a text's or a box's look takes: what decoration_paint and decoration_text
/// read.
const std::vector<std::string>& decoration_style_keys();
/// The keys an arrow between decorations takes: its line's colour, width, dashes and opacity,
/// and its heads.
const std::vector<std::string>& arrow_style_keys();
/// The keys a legend's look takes: its frame's (a box's) and its text's colour, size and slant,
/// what legend.cpp draws (`fontStyle` is read for its italic bit, as `italic`).
const std::vector<std::string>& legend_style_keys();
/// Whether a style key takes a number (or, for an on/off key, `1`/`0`).
bool numeric_style_key(std::string_view key);
/// Whether a style key is on or off (`dashed`, `rounded`, `endFill`, …).
bool boolean_style_key(std::string_view key);
/// Whether a style key (`fill`, `fontColor`, …) or a theme's key (`background`, `surface`, …) takes
/// a colour.
bool color_style_key(std::string_view key);
/// The values of a line's `edgeStyle` that DiaDraw draws itself: `none` (straight), `perpendicular`
/// (straight between square stubs) and `orthogonalEdgeStyle` (right angles), in the order
/// completion and the editors offer them.
std::span<const std::string_view> edge_styles();
/// Whether an `edgeStyle` is drawn here at right angles: `orthogonalEdgeStyle`, and draw.io's
/// styles that DiaDraw draws so, which imported lines keep (`elbowEdgeStyle`, `isometricEdgeStyle`,
/// `entityRelationEdgeStyle`, `segmentEdgeStyle`, `sideToSideEdgeStyle`, `topToBottomEdgeStyle`,
/// `manhattanEdgeStyle`).
bool right_angled_edge_style(std::string_view value);
/// Whether `value` is an `edgeStyle` a line can have: one of edge_styles, one of draw.io's
/// right-angled styles, or draw.io's `sequenceEdgeStyle` and `loopEdgeStyle`, which are drawn as
/// the layout routes the line.
bool known_edge_style(std::string_view value);
/// The style keys that change a base shape's outline (draw.io's names and defaults). Unset, each
/// shape keeps DiaDraw's own look.
struct ShapeParams {
    /// `size`: a cube's depth, a note's folded corner, a lifeline's head, a swimlane's header
    /// (which then alone takes the fill, its body taking `bodyFill`), how far an octagon's corners
    /// are cut.
    std::optional<double> size;
    /// `horizontal=0`: a swimlane's header runs down its left side.
    bool sideways = false;
    /// `direction` of a cube: `east` puts its depth at the top left (draw.io's default), `south` at
    /// the top right, `west` at the bottom right, `north` at the bottom left. Empty: the top right,
    /// as DiaDraw's own cube, which without a size too is 15% of the box deep.
    std::string direction;
    /// A folder's square tab (`tabWidth`, `tabHeight`, `tabPosition` left or right); without
    /// either size the folder has DiaDraw's slanted tab. A frame's name tab takes the same two
    /// sizes (draw.io's `width` and `height` of a umlFrame); without them it fits the name.
    std::optional<double> tab_width, tab_height;
    std::string tab_position;
    /// A module's two jetties on its left edge (`jettyWidth`, `jettyHeight`).
    double jetty_width = 20, jetty_height = 10;
    /// A lifeline's head (`participant`): draw.io's `umlActor` draws a stick figure, anything else
    /// a box. `lifelineDashed=0` draws its line solid.
    std::string participant;
    bool lifeline_dashed = true;
    /// A frame's, swimlane's or UML container's `bodyFill` (draw.io's swimlaneFillColor): the
    /// colour of its body, behind the tab or below the header (a node's or a state's whole box), as
    /// an SVG attribute value. Empty: unfilled, when set
    /// (`body_fill_set`); unset, a swimlane's body takes the fill.
    std::string body_fill;
    /// Whether `bodyFill` is set (`none` included): a swimlane without one fills its body as its
    /// header; a frame's body is unfilled either way.
    bool body_fill_set = false;
};

/// The shape parameters an inline style (or style block) sets.
ShapeParams shape_params(const Style& style);

/// The room a cube's depth takes off its face, on its top or bottom and on one side, as shape_svg
/// draws a cube with the shape parameters `style` sets: `size` deep (20 without one) where its
/// `direction` puts the depth (the top and the right by default), or nothing for a cube with
/// neither, which shows no face of its own. A UML node draws its title and holds its children on
/// its face.
ContainerPadding cube_face_inset(const Style& style);

/// SVG for a base shape's outline in a box; `paint` holds fill and stroke attributes.
std::string shape_svg(const std::string& shape, const Box& b, const std::string& paint,
    bool rounded = false, const ShapeParams& params = { });

/// The width of a line of text at `font_size` in `face` (base/text_metrics.hpp): Inter's advance
/// widths by default, which the default theme draws in.
double text_width(std::string_view text, double font_size, Face face = Face::Inter);

/// The fontStyle bits of each code point of `name` that the style key fontRuns (`count:bits,…`,
/// counting code points, line breaks too) gives; empty when the runs are malformed or do not add up
/// to the name.
[[nodiscard]] std::vector<int> font_run_bits(std::string_view runs, std::string_view name);
/// The fontStyle bits of each line of a name that the style key lineFontStyles (`0,1`) gives.
[[nodiscard]] std::vector<int> line_font_styles(std::string_view styles);

/// The limits a flowchart loop drawn on `box` has round its body: the begin limit at its top and
/// the end limit at its bottom, centred, each as wide as `name` needs at `font_size` and no wider
/// than the loop.
struct LoopLimits {
    Box begin, end;
};
LoopLimits loop_limits(const Box& box, std::string_view name, double font_size);
/// Splits text into lines that fit `width` in `face`; explicit newlines always break.
std::vector<std::string> wrap_text(
    std::string_view content, double width, double font_size, Face face = Face::Inter);

/// Node and label sizes that match how `render_svg` draws them.
Measure create_measure(const Theme& theme = default_theme(), const ShapeResolver& shapes = { },
    const KindResolver& kinds = { });

/// An element as a library kind draws it: the kind's shape when the element has none.
Element with_kind(const Element& element, const std::optional<KindArt>& kind);
/// The same, looking the element's kind up in the libraries.
Element with_kind(const Element& element, const KindResolver& kinds);

/// The lines a view draws to an interface drawn as a ball or a socket: any that provides it (a
/// ball) and any that requires it (a socket).
struct InterfaceSides {
    bool provided = false;
    bool required = false;
};

/// The pieces of a rendered diagram, for hosts that wrap it in their own `<svg>`.
struct SvgScene {
    double width = 0;
    double height = 0;
    std::string view_box;
    /// Markers, background and the diagram itself.
    std::string content;
    /// The UML interfaces drawn as a ball, a socket or both: those a `uml:provides` or
    /// `uml:requires` line ends at, drawn as the uml library's interface with no members, with the
    /// lines the view draws to each. A canvas joins one dropped on another when that connects
    /// something (editor::joining_connects, editor::Session::join_interfaces).
    std::map<std::string, InterfaceSides, std::less<>> interface_symbols;
};

/// Draws a laid-out view as SVG, without the outer `<svg>` element.
SvgScene render_scene(
    const ResolvedView& view, const Geometry& geometry, const RenderOptions& options = { });
/// A standalone SVG document.
std::string render_svg(
    const ResolvedView& view, const Geometry& geometry, const RenderOptions& options = { });

} // namespace dd
