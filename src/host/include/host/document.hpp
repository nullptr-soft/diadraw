#pragma once

// One open .draw file as every native shell edits it: the core session (with libraries resolved
// next to the file), its views and the one on the canvas, the status line, and canvas gestures
// turned into text changes. Shells keep only widgets: a text view, a canvas
// (dd::canvas::Canvas) and menus.

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/result.hpp"
#include "diadraw/canvas/canvas.hpp"
#include "diadraw/complete/complete.hpp"
#include "diadraw/dsl/format.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/editor/steps.hpp"
#include "diadraw/render/display_list.hpp"
#include "host/field_editors.hpp"
#include "host/files.hpp"

namespace dd::host {

/// A diagram file in another format, imported as DiaDraw text.
struct Imported {
    std::string text;
    /// What the import could not carry over, for the status line ("" when everything came across).
    std::string report;
};
/// Reads and imports a Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN or CMMN file, with local
/// includes read from disk and the draw.io stencil index when available. `keep_drawio_properties`
/// off leaves out the `drawio.*` properties other than `drawio.id`.
Result<Imported> import_file(const std::string& path, bool keep_drawio_properties = true);

/// A text change for the shell to apply to its text view as one undo step: `edits` are UTF-8
/// byte offsets into the text before, last edit first (so earlier offsets stay valid).
struct Change {
    std::vector<dsl::TextEdit> edits;
    /// Set when the change could not be made in place and the file was reprinted.
    std::optional<std::string> note;
    /// Lines the change named for their routes, and derived ids that moved with them: the shell
    /// keeps its selection on the same lines with editor::follow_line_renames.
    std::vector<op::RenameRelationships::Rename> renamed_lines;
};

/// An element's editable properties as text, one string per inspector field, and what the
/// inspector needs to know to show them (`port`). Empty optional fields (`shape`,
/// `description`, `style`) mean "not set".
struct ElementFields {
    std::string id; ///< which element
    /// The last part of the id, as the declaration writes it (`web` for `shop.web`); another one
    /// renames the element and every reference to it (see Document::update).
    std::string local_id;
    std::string kind;
    std::string name;
    /// Comma-separated, as the tags: `entity, Java`.
    std::string classifiers;
    std::string shape;
    std::string description;
    /// Comma-separated: `external, legacy`.
    std::string tags;
    /// As inline `style "…"` takes it: `fill=#dae8fc;stroke=#6c8ebf`.
    std::string style;
    /// One `key=value` per line.
    std::string props;
    /// The lines of its compartments, one per line, each its compartment's word and then its text
    /// (`attribute + name: String`, `method + pay()`), in the order the text writes them.
    std::string compartments;
    /// The full id of the element this one is attached to (`on ship`), or the name of the line it
    /// is on (`on enrol`); empty for none.
    std::string on;
    /// The facts its kind declares (`trigger message`), one `name value` clause per line, a text
    /// in quotes; an element by its full id. A fact with several values takes a line for each.
    std::string facts;
    /// The facts the element's kind declares and what each takes, for the Facts field's hint:
    /// `trigger: none, message or timer; interrupting: true or false`. Filled by Document::fields;
    /// fields_of and apply_fields leave it alone.
    std::string facts_hint;
    /// The full ids of the groups this one is in (`in finance europe`), comma-separated.
    std::string in;
    /// The `style` blocks that apply to the element, one `selector: key=value;…` per line (see
    /// host/styles.hpp). Filled by Document::fields; fields_of and apply_fields leave it alone.
    std::string shared_styles;
    /// Whether the element is a port (its kind is `port` or built on it), so the style editor
    /// shows the keys only a port has (StyleKey::port_only). Filled by Document::fields.
    bool port = false;
    /// Whether the element is drawn with a body apart from its header or tab (a frame, a swimlane,
    /// a UML container holding others), so the style editor shows its Body fill
    /// (StyleKey::body_only); also when its style has one, so it can be seen and cleared. Filled
    /// by Document::fields.
    bool body = false;
    /// A picker for each fact of its kind that names an element (a c4 instance's `of`), shown
    /// under the Facts field. Filled by Document::fields.
    std::vector<FactPicker> fact_pickers;
};

/// The element with `fields` applied to it (the parts of `element` the fields do not cover stay).
/// An empty Name is an empty label (`""`): the element has no name of its own (a kind that draws
/// its label, or a C4 instance, draws that instead).
/// `model` tells whether an edited `on` names an element or a line; without it, an element.
Element apply_fields(Element element, const ElementFields& fields, const Model* model = nullptr);
ElementFields fields_of(const Element& element);
/// Compartment lines as the Compartments field shows them: one per line, the word first.
[[nodiscard]] std::string compartments_text(const std::vector<Compartment>& compartments);
/// The compartments a Compartments field's text says: each non-blank line's first word names its
/// compartment, and the rest of the line, trimmed, is its text.
[[nodiscard]] std::vector<Compartment> compartments_from_text(std::string_view text);

/// What Draw as Connectors… asks for, in every app.
inline constexpr std::string_view kConnectorLabelPrompt
    = "The label both connectors of the line show, such as A";

/// The one line selected, which Draw as Connectors… and Draw as Line draw; nullopt unless the
/// selection is exactly one line. A copy, so it outlives a refresh of the selection.
[[nodiscard]] std::optional<std::string> selected_line(const editor::Selection& selection);

/// A relationship's editable properties as text, one string per inspector field, as for elements.
struct RelationshipFields {
    std::string id; ///< which relationship; not editable
    /// The ends as the text writes them (`web`, `api.http`), for the inspector's title; not
    /// editable.
    std::string source;
    std::string target;
    /// The explicit id in `name = a -> b`; empty for an id derived from the ends.
    std::string name;
    std::string label;
    /// Comma-separated, as for elements.
    std::string classifiers;
    /// `->` or `<->`.
    std::string arrow;
    /// The relationship's kind (`async`, `uml:inherits`); empty for none.
    std::string kind;
    /// Comma-separated, as for elements.
    std::string tags;
    std::string style;
    /// One `key=value` per line.
    std::string props;
    /// Each end's facts (`source "owner" multiplicity "1" composite`), as the text writes them;
    /// empty for a fact the end does not say. A field left as it was keeps its fact as written. The
    /// role and the multiplicity are text.
    std::string source_role;
    std::string source_multiplicity;
    /// `navigable`, `not navigable` or empty (see navigable_choices in host/field_editors.hpp).
    std::string source_navigable;
    /// `shared`, `composite` or empty (see aggregation_choices).
    std::string source_aggregation;
    /// `owned` or empty (see owned_choices).
    std::string source_owned;
    /// One `qualifier "…"` text per line: `id: UUID`.
    std::string source_qualifiers;
    std::string target_role;
    std::string target_multiplicity;
    std::string target_navigable;
    std::string target_aggregation;
    std::string target_owned;
    std::string target_qualifiers;
    /// As for elements: `condition "paid"`, one per line, and the hint
    /// Document::relationship_fields fills with what the line's kind declares.
    std::string facts;
    std::string facts_hint;
    /// The full ids of the groups this line is in, comma-separated, as for elements.
    std::string in;

    /// The arrow as the text writes it, the kind in it: `->`, `->>`, `-[uml:inherits]->`, `<->`, …,
    /// for an inspector's title.
    [[nodiscard]] std::string written_arrow() const;
};

/// The relationship with `fields` applied to it (its id and ends stay; `name` is applied by
/// Document::update, since it can change other ids). An arrow other than the two is left as it was.
Relationship apply_fields(Relationship relationship, const RelationshipFields& fields);
RelationshipFields fields_of(const Relationship& relationship);
/// Which way a relationship points: `->`, or `<->` both ways. Its kind is apart (`kind`).
std::string arrow_of(const Relationship& relationship);

class Document {
public:
    /// `file` is where the document lives (or would), for resolving its libraries.
    Document(std::string text, std::string file);

    [[nodiscard]] editor::Session& session() { return session_; }
    [[nodiscard]] const std::string& text() const { return session_.source(); }
    /// The person typed: the text view's whole text.
    void set_text(const std::string& text);

    [[nodiscard]] const std::vector<std::string>& views() const { return views_; }
    [[nodiscard]] const std::string& view() const { return view_; }
    void choose_view(const std::string& id) { view_ = id; }

    struct Refreshed {
        std::optional<editor::ViewRender>
            render; ///< nothing when there is no view or layout failed
        std::string status;
        bool error = false;
    };
    /// Updates the views (keeping the current one if it still exists) and renders it.
    Refreshed refresh();

    // Gestures. Each returns the change to apply, nothing when the gesture changes nothing, or an
    // error message. The session already holds the new text.
    Result<std::optional<Change>> drop(const std::string& element, const Box& box, bool freeform);
    /// A node dropped into another container, or out of its own (`parent` empty: to the top level),
    /// as the canvas reports it: see editor::Session::reparent. `moved` is its id afterwards, so
    /// the shell can keep it selected.
    Result<std::optional<Change>> reparent(const std::string& element, const std::string& parent,
        const Box& box, bool freeform, std::string* moved = nullptr);
    /// Several selected nodes dragged together by `offset`: one change that pins each where it
    /// lands.
    Result<std::optional<Change>> move(
        const std::vector<std::string>& elements, const Point& offset);
    /// A note, text, box or legend of the view dragged so its top-left corner is at `at` (diagram
    /// units): `at X, Y` in place of its anchor (editor::ViewEdit::move_decoration).
    Result<std::optional<Change>> move_decoration(std::size_t index, const Point& at);
    /// A node resized on the canvas: `pin … size` in a fixed view, `size …` in the others.
    Result<std::optional<Change>> resize(const std::string& element, const Box& box);
    /// Sizes elements to fit their content in the current view (see editor::ViewEdit::fit).
    Result<std::optional<Change>> fit(const std::vector<std::string>& elements);
    /// A node turned on the canvas (`rotate … degrees`; 0 removes it).
    Result<std::optional<Change>> rotate(const std::string& element, double degrees);
    /// Bend points dragged on the canvas of a fixed view (`route a -> b via …`).
    Result<std::optional<Change>> reroute(
        const std::string& relationship, const std::vector<Point>& points);
    Result<std::optional<Change>> connect(const std::string& source, const std::string& target);
    /// Draws a line as a pair of connectors labelled `label` in the current view, or with nullopt
    /// as a line again (see editor::ViewEdit::connector). The label is trimmed. Drawing as a line
    /// a line without connectors in the view is an error, so the menu item says so.
    Result<std::optional<Change>> set_connector(
        const std::string& relationship, std::optional<std::string> label);
    /// The label of the line's connectors in the current view; nullopt when it is drawn as a line.
    [[nodiscard]] std::optional<std::string> connector_label(const std::string& relationship) const;
    /// What Draw as Connectors… suggests: the label the line's connectors have, or one no
    /// connector in the current view has (A, B, … then A1, …).
    [[nodiscard]] std::string suggested_connector_label(const std::string& relationship) const;
    Result<std::optional<Change>> rename(const std::string& element, const std::string& name);
    Result<std::optional<Change>> relabel(
        const std::string& relationship, const std::optional<std::string>& label);
    Result<std::optional<Change>> remove(const editor::Selection& selection);
    /// Moves one end of a relationship onto `element`; `reconnected` is the relationship's id
    /// afterwards (an id derived from its endpoints changes with them).
    Result<std::optional<Change>> reconnect(const std::string& relationship, editor::End end,
        const std::string& element, std::string* reconnected = nullptr);
    /// The predefined styles the current view's theme offers, as the inspector's swatch row shows
    /// them for `selection` (see editor::style_swatches), each colour as `#rrggbb` or empty.
    [[nodiscard]] std::vector<editor::StyleSwatch> style_swatches(
        const editor::Selection& selection) const;
    /// A swatch clicked: gives the selection the predefined style `tag`, or takes it off when every
    /// selected item has it (see editor::tag_look_operation). One change for the whole selection.
    Result<std::optional<Change>> set_style_tag(
        const editor::Selection& selection, const std::string& tag);
    /// Sets an element's properties from an inspector (see ElementFields). A new `local_id` renames
    /// it first (see rename_element); `renamed` is its id afterwards.
    Result<std::optional<Change>> update(
        const ElementFields& fields, std::string* renamed = nullptr);
    /// Renames an element: `to_typed` trimmed replaces the last part of its id, and every reference
    /// to it (and to its descendants) follows (see editor::rename_element). `renamed` is its id
    /// afterwards.
    Result<std::optional<Change>> rename_element(
        const std::string& element, const std::string& to_typed, std::string* renamed = nullptr);
    /// The element whose name is written at `offset` (UTF-8 bytes into the text), in its
    /// declaration or a reference to it, for a text view's Rename; nothing elsewhere.
    [[nodiscard]] std::optional<std::string> element_at(std::size_t offset) const;
    /// A caret for element_to_rename that names no element, for a shell with no text cursor at
    /// hand.
    static constexpr std::size_t kNoCaret = std::numeric_limits<std::size_t>::max();
    /// The element a Rename command acts on: the one named at `caret` (as element_at) when the text
    /// has the focus; else the one element `selection` holds; else (a menu takes the focus from the
    /// text) the one at `caret`.
    [[nodiscard]] std::optional<std::string> element_to_rename(
        const editor::Selection& selection, bool text_focused, std::size_t caret) const;
    /// What Rename Element… says when it has no element to act on (the web app says the same).
    static constexpr std::string_view kNothingToRename
        = "Put the cursor on an element's name, or select one element, to rename it";
    /// `selection` after element `from` was renamed to `to`: it and its descendants under their new
    /// ids, and only the relationships that still exist (an id derived from the ends changes).
    [[nodiscard]] editor::Selection follow_rename(
        editor::Selection selection, const std::string& from, const std::string& to) const;
    /// The fields of an element's inspector whose typed value update() would refuse, and why,
    /// without changing anything: `id`, `kind`, `shape` and `style` (see editor::element_problems)
    /// and `shared-styles`. Empty when the edit applies, or the element no longer exists.
    [[nodiscard]] std::vector<editor::FieldProblem> problems(const ElementFields& typed) const;
    /// The same for a relationship's: `name`, `kind` and `style` (see
    /// editor::relationship_problems).
    [[nodiscard]] std::vector<editor::FieldProblem> problems(const RelationshipFields& typed) const;
    /// Applies an operation an inspector built (see host/styles.hpp).
    Result<std::optional<Change>> apply(const Operation& operation);
    /// The inspector fields of an element, or nothing when it does not exist.
    [[nodiscard]] std::optional<ElementFields> fields(const std::string& element) const;
    /// Sets a relationship's properties and name from an inspector (see RelationshipFields);
    /// `renamed` is its id afterwards, which a new name changes.
    Result<std::optional<Change>> update(
        const RelationshipFields& fields, std::string* renamed = nullptr);
    /// The inspector fields of a relationship, or nothing when it does not exist.
    [[nodiscard]] std::optional<RelationshipFields> relationship_fields(
        const std::string& relationship) const;
    /// What fits at `caret` (UTF-8 bytes) in `text`, the text view's text, ranked (dd::complete).
    /// The text view's text may be newer than the document's, still waiting for set_text: the
    /// document's parse is read up to the first change (dd::complete::complete with an older
    /// parse). complete::Completer decides when to ask.
    [[nodiscard]] complete::Result complete(std::string_view text, std::size_t caret) const;

    /// What the inspector's pickers offer: kinds and shapes (the document's libraries' too), and
    /// the tags and classifiers the model uses (see host/field_editors.hpp).
    [[nodiscard]] FieldChoices choices() const;
    /// The notations the document's libraries declare, which a view picks (choices().notations
    /// without the rest); valid until the next edit.
    [[nodiscard]] const std::vector<Choice>& notations() const;
    // Scenario steps, for the steps panel a sequence view shows (see diadraw/editor/steps.hpp).
    /// The scenario the current view draws; empty for a view of elements, where the panel hides.
    [[nodiscard]] std::string scenario() const;
    /// The rows of the current view's scenario, top to bottom.
    [[nodiscard]] std::vector<editor::StepRow> steps() const;
    /// What the panel's Add menu offers, naming the scenario's participants.
    [[nodiscard]] std::vector<editor::StepTemplate> step_templates() const;
    /// Makes a steps panel's edit on row `row` of the current view's scenario (see
    /// editor::edit_scenario_steps): `text` is what Add and an edited row write. `selected` is the
    /// row to select afterwards, or nothing.
    Result<std::optional<Change>> edit_steps(editor::StepEdit edit, std::optional<std::size_t> row,
        const std::string& text = { }, std::optional<std::size_t>* selected = nullptr);
    /// Makes a sequence view canvas's edit of the current view's scenario (see
    /// editor::edit_scenario_on_canvas). `selected` is the row to select afterwards, or nothing.
    Result<std::optional<Change>> edit_steps_on_canvas(
        const editor::StepGesture& gesture, std::optional<std::size_t>* selected = nullptr);
    // Views. Each moves the canvas to the view it leaves the person in (the new one, the renamed
    // one, or the first one after a removal).
    /// A name a new view could take (`view1`, `view2`, …), to offer when asking for one.
    [[nodiscard]] std::string fresh_view() const;
    /// Adds a view named `id_typed` trimmed (as typed into a dialog), showing what the current
    /// view's scope holds (`include *`), and shows it.
    Result<std::optional<Change>> add_view(const std::string& id_typed);
    /// A name a new scenario could take (`scenario1`, `scenario2`, …), to offer when asking for
    /// one.
    [[nodiscard]] std::string fresh_scenario() const;
    /// New Sequence Diagram: adds a scenario named `id_typed` trimmed, whose first message goes
    /// between two elements of the current view (editor::add_scenario_operation), and shows the
    /// view that draws it.
    Result<std::optional<Change>> add_scenario(const std::string& id_typed);
    /// Removes the current view from the text; an error for the only view.
    Result<std::optional<Change>> remove_view();
    /// Gives the current view the id `to_typed` trimmed.
    Result<std::optional<Change>> rename_view(const std::string& to_typed);

    /// What Clear Canvas leaves: an empty diagram.
    static constexpr std::string_view kEmptyText = "model {\n}\n";
    /// Clear Canvas: replaces the whole text with kEmptyText as one change, so one undo brings the
    /// diagram back; nothing when the text is that already. The canvas moves to the empty
    /// diagram's one view on the next refresh().
    Result<std::optional<Change>> clear();
    /// Format Document: reindents, respaces and, as `options` say, wraps the text
    /// (dsl::format_source), as one change covering what differs; nothing when the text is
    /// formatted already.
    Result<std::optional<Change>> format(const dsl::FormatOptions& options);
    /// What every native shell's Clear Canvas confirmation says, under the question "Clear the
    /// canvas?". The web app has the same words in src/apps/web/src/app.ts.
    static constexpr std::string_view kClearDetail
        = "Everything in this diagram is removed, including changes that are not saved. Undo "
          "brings it back.";

    /// Adds an element of `kind` to the current view's scope; `created` is its id. `kind` is an
    /// AddChoice's value: a kind without a library (`process`), or a library's kind as
    /// `library:kind` (`flowchart:loop`), by the library's name and written under the alias the
    /// document gives that library. A document that does not use it yet gets its `use` line in the
    /// same change (`use "flowchart@^1" as fc`, or `fc2` when `fc` is taken), so one undo takes
    /// both away. A kind drawn as a row (`er:attribute`) goes into the one element `selection`
    /// holds when that is drawn as a table (an entity), or beside it when it is a row
    /// (editor::Session::row_parent).
    Result<std::optional<Change>> add(const std::string& kind, std::string* created = nullptr,
        const editor::Selection& selection = { });
    /// Add Port: adds a child of kind `port` to `owner` (`port1 = port "New port"` in its body),
    /// drawn on its edge wherever the owner is drawn; `created` is its id. A port holds nothing, so
    /// an owner that is a port is refused.
    Result<std::optional<Change>> add_port(
        const std::string& owner, std::string* created = nullptr);
    /// Add Provided Interface and Add Required Interface: a new `uml:interface` beside `owner` (a
    /// port's beside the port's owner, since a port holds nothing), and a line from `owner` to it,
    /// `uml:provides` (a ball) or `uml:requires` (a socket); with `use "uml@^1"` when the document
    /// uses no uml library yet, all one change. `created` is the interface's id.
    Result<std::optional<Change>> add_interface(
        const std::string& owner, bool provided, std::string* created = nullptr);
    /// Provided ⇄ Required: turns a `uml:provides` line into a `uml:requires` one, or back, in the
    /// alias the document uses for the uml library. Any other line is refused.
    Result<std::optional<Change>> switch_interface_line(const std::string& relationship);
    /// An interface drawn as a ball or a socket dropped on another in the current view: see
    /// editor::Session::join_interfaces.
    Result<std::optional<Change>> join_interfaces(
        const std::string& dropped, const std::string& onto);
    /// Whether switch_interface_line takes `relationship`, so a menu item can be enabled.
    [[nodiscard]] bool is_interface_line(const std::string& relationship) const;
    /// Open Inside: shows what `element` holds, in a view of it (`view … of element`): the current
    /// view when it is one, else the first; otherwise a new one named after it (`post`, or `post2`,
    /// `post3`… when that view exists), in which Add makes children of it. `opened` is the view
    /// shown. An existing view gives no change, so the shell refreshes to show it.
    Result<std::optional<Change>> open_inside(
        const std::string& element, std::string* opened = nullptr);

    [[nodiscard]] std::optional<LayoutHint> preview_drop(
        const std::string& element, const Box& box, bool freeform);
    [[nodiscard]] std::string name_of(const std::string& element) const;
    [[nodiscard]] std::string label_of(const std::string& relationship) const;
    /// Where an element's name is declared in the text (UTF-8 bytes), to reveal it on selection.
    [[nodiscard]] std::optional<dsl::Span> declaration_of(const std::string& element) const;
    /// What to reveal in the text for a canvas selection: the name of its one element (whatever
    /// else is selected with it), else, with no element and one group, that group's head (`group
    /// "Backend"`, without the blanks before its brace), else, with no element or group and one
    /// decoration, its whole line (look included); nothing otherwise.
    [[nodiscard]] std::optional<dsl::Span> revealed(const editor::Selection& selection) const;

    /// Points a canvas's lookups (names, labels, drop preview) at this document. The shell still
    /// wires the callbacks that change the text, since it has to apply the change.
    void attach(canvas::Canvas& canvas);

    // Exports of the current view (SVG, PNG at 2×, PDF) or of every view (draw.io, BPMN pages).
    Result<std::string> svg();
    Result<std::string> png();
    Result<std::string> pdf();
    std::string drawio();
    std::string bpmn();

private:
    Result<std::optional<Change>> changed(
        Result<dsl::SourceUpdate> update, const std::string& before);
    /// Applies an inspector's fields other than the id.
    Result<std::optional<Change>> update_fields(const ElementFields& fields);

    editor::Session session_;
    std::string file_;
    /// The document's libraries, and the kinds and shapes choices() lists from them, by the `use`
    /// lines they were resolved for.
    struct Libraries {
        std::string key;
        library::LibrarySet set;
        FieldChoices choices;
        /// What completion reads of them, made when it first asks: the palette without drawings,
        /// and the libraries a `use` can name.
        std::optional<complete::Libraries> completion;
    };
    mutable std::optional<Libraries> libraries_;
    const Libraries& libraries() const;
    /// The Id problem problems() last found, for the text, element and Id it was found for: the
    /// check is a dry run of the rename, and an inspector asks on every keystroke in any field.
    struct IdCheck {
        std::string source, element, local_id;
        std::optional<std::string> problem;
    };
    mutable std::optional<IdCheck> id_check_;
    /// The text view's text parsed for completion when it is a line or more ahead of the document
    /// (a new line typed before the pause that syncs it): the keys typed on that line read it.
    struct TypingParse {
        std::string text;
        dsl::ParseResult parsed;
    };
    mutable std::optional<TypingParse> typing_parse_;
    std::vector<std::string> views_;
    std::string view_;
};

/// One entry of the Add panel.
struct AddChoice {
    /// What Document::add takes: `process`, or `flowchart:loop` for a built-in library's kind.
    std::string value;
    /// What the panel shows under the entry's picture: `process`, `Loop`.
    std::string label;
    /// Its library's group (`Flowchart`); empty for the built-in kinds, which come first.
    std::string group;
    /// The section of the group (`Operations`, `Data and media`), as the library groups its kinds.
    std::string section;
    bool operator==(const AddChoice&) const = default;

    /// The heading the Add panel shows an entry under: `Basic` for the built-in kinds, else its
    /// group and section (`Flowchart · Operations`). Entries that follow each other share their
    /// heading.
    [[nodiscard]] std::string heading() const;
    /// Whether the Add panel's search finds this: its label, value or heading holds `query` without
    /// its outer spaces, letter case aside (ASCII). Every entry matches an empty query.
    [[nodiscard]] bool matches(std::string_view query) const;
};
/// What the toolbar's Add offers: the built-in kinds, then the flowchart and uml libraries' kinds,
/// each library's by category (in the order its manifest first names them).
[[nodiscard]] const std::vector<AddChoice>& add_choices();
/// Whether `value` is one of add_choices()' entries (`process`, `flowchart:loop`).
[[nodiscard]] bool is_add_choice(std::string_view value);
/// An Add entry's picture in the Add panel: an element of its kind, unnamed, as the canvas draws it
/// in the default theme, scaled to fit a `size` × `size` page and centred on it. Each picture is
/// drawn once per size and kept, so a panel can ask again whenever it paints (pass a fixed size,
/// not one that changes with the widget); safe from any thread. Nothing for a value that is not an
/// entry or a kind that cannot be drawn alone (an exclusive arc).
[[nodiscard]] std::shared_ptr<const draw::DisplayList> add_choice_icon(
    std::string_view value, double size);

} // namespace dd::host
