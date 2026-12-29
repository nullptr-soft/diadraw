#pragma once

// Typed operations, a port of packages/core/src/operations.ts.
//
// Every change to a model, from the text editor or the canvas, is one of these operations.
// Applying one validates it and returns the inverse that undoes it.

#include <map>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

#include "diadraw/base/result.hpp"
#include "diadraw/model/model.hpp"

namespace dd {

struct Operation;

namespace op {

    struct AddElement {
        Element element;
        bool operator==(const AddElement&) const = default;
    };
    struct RemoveElement {
        ElementId id;
        bool operator==(const RemoveElement&) const = default;
    };
    struct RenameElement {
        ElementId id;
        std::string name;
        bool operator==(const RenameElement&) const = default;
    };
    /// Gives element `id` the id `to`, keeping its parent (only the part after the last dot
    /// changes) and its place in the model's order. Its descendants' ids follow (`shop.web` →
    /// `store.web` when `shop` becomes `store`), and so does every reference: parents, relationship
    /// ends, view scopes, selectors, hints, sequence steps and decorations. `relationships` and
    /// `groups` change those ids at the same time, old id → new, as ids derived from element ids do
    /// (`a->b`, `shop/Edge`); `route`s and memberships follow them. `name`, when set, is the
    /// element's name afterwards: one the text does not write shows its id, so it changes with it.
    struct ChangeElementId {
        ElementId id;
        ElementId to;
        std::map<RelationshipId, RelationshipId> relationships;
        std::map<GroupId, GroupId> groups;
        std::optional<std::string> name;
        bool operator==(const ChangeElementId&) const = default;
    };
    /// Moves element `id` into another element, `parent`, or with none to the top level, keeping
    /// the last part of its id: `shop.web` moved into `edge` becomes `edge.web`. Its descendants'
    /// ids and every reference follow, as for ChangeElementId, and so do `relationships` and
    /// `groups`, the ids derived from it (old id → new). In the model's order it goes in front of
    /// `before` when set (an element that is not moved), else after the last of `group`'s elements
    /// in the new body when there is one, else after the new parent's last descendant (with no
    /// parent, last). It sits in group `group` afterwards (none: in no group); a group's elements
    /// are declared in it. The lines declared inside it, `lines` (their ids before the move, in the
    /// model's order), move with it in the relationships' order too: after `after_line` (an id
    /// before the move), or first. The parent must exist and be neither the element nor inside it,
    /// and the element's id must be its parent's and its own name (`shop.web` in `shop`), so the
    /// move has an inverse. The inverse puts it back in front of its next sibling in the same body
    /// (parent and group), else last in that body; an element in front of a `group` block of its
    /// parent goes back after it, as `before` names an element, not a block, and the only element
    /// of a group goes back last in its parent, as the model does not say where the emptied block
    /// is.
    struct MoveElement {
        ElementId id;
        std::optional<ElementId> parent;
        std::optional<ElementId> before;
        std::optional<GroupId> group;
        std::map<RelationshipId, RelationshipId> relationships;
        std::map<GroupId, GroupId> groups;
        std::vector<RelationshipId> lines { };
        std::optional<RelationshipId> after_line { };
        bool operator==(const MoveElement&) const = default;
    };
    /// Sets what an element says about itself, as a canvas inspector edits it: kind, name,
    /// `classifier`s, `shape`, `tag`s, `description`, `style` and `prop`s, all taken from
    /// `element`. Its id, parent, group and ports are where it sits in the model and must match the
    /// existing element's.
    struct UpdateElement {
        Element element;
        bool operator==(const UpdateElement&) const = default;
    };
    struct AddRelationship {
        Relationship relationship;
        bool operator==(const AddRelationship&) const = default;
    };
    struct RemoveRelationship {
        RelationshipId id;
        bool operator==(const RemoveRelationship&) const = default;
    };
    /// Moves a relationship's ends: `source` and `target` replace its endpoints (either may stay as
    /// it was). `renames` changes relationship ids at the same time, old id → new, all at once, and
    /// every `route` that names them follows; the text uses it for ids derived from endpoints
    /// (`a->b`), which change when an endpoint moves. The relationship's own id may be among them.
    struct ReconnectRelationship {
        RelationshipId id;
        Endpoint source;
        Endpoint target;
        std::map<RelationshipId, RelationshipId> renames;
        bool operator==(const ReconnectRelationship&) const = default;
    };
    struct SetRelationshipLabel {
        RelationshipId id;
        std::optional<std::string> label;
        bool operator==(const SetRelationshipLabel&) const = default;
    };
    /// Sets what a relationship says about itself, as a canvas inspector edits it: label,
    /// `classifier`s, arrow (line and direction), `tag`s, `style` and `prop`s, all taken from
    /// `relationship`. Its id and endpoints must match the existing relationship's.
    struct UpdateRelationship {
        Relationship relationship;
        bool operator==(const UpdateRelationship&) const = default;
    };
    /// Gives relationships new ids, all at once (so `a`→`b` and `b`→`c` can go together), and moves
    /// the views' routes along with them. Each relationship keeps its place in the model's order.
    struct RenameRelationships {
        struct Rename {
            RelationshipId from;
            RelationshipId to;
            bool operator==(const Rename&) const = default;
        };
        std::vector<Rename> renames;
        bool operator==(const RenameRelationships&) const = default;
    };
    struct AddGroup {
        Group group;
        bool operator==(const AddGroup&) const = default;
    };
    struct RemoveGroup {
        GroupId id;
        bool operator==(const RemoveGroup&) const = default;
    };
    struct AddView {
        View view;
        bool operator==(const AddView&) const = default;
    };
    struct RemoveView {
        ViewId id;
        bool operator==(const RemoveView&) const = default;
    };
    /// Gives view `id` the id `to`; it keeps its place among the views and everything it holds.
    struct RenameView {
        ViewId id;
        ViewId to;
        bool operator==(const RenameView&) const = default;
    };
    /// Replaces a view wholesale; mostly the inverse of edits that touch several parts of it.
    struct ReplaceView {
        View view;
        bool operator==(const ReplaceView&) const = default;
    };
    struct SetLayout {
        ViewId view;
        LayoutOptions layout;
        bool operator==(const SetLayout&) const = default;
    };
    /// Sets what view `view` shows: both of its selector lists, whole. Each selector is `*`, `**`
    /// (in `include` only), a kind or a tag, or an element of the model. An empty `include` is
    /// written as `include *`, and as no `include` in a scenario's view, which then shows its
    /// participants.
    struct SetSelectors {
        ViewId view;
        std::vector<Selector> include;
        std::vector<Selector> exclude;
        bool operator==(const SetSelectors&) const = default;
    };
    /// Sets what view `view` is of: element `scope`, scenario `scenario`, or with neither the whole
    /// model. The rest of the view stays, but for what it says by default: between a scenario's
    /// view and another, the usual layout of the one becomes that of the other. A view that becomes
    /// a scenario's shows its participants when it showed everything; one that stops being a
    /// scenario's shows everything when it showed the participants, and numbers no messages. In
    /// text, a name of the view that found nothing may find an element from there, and an
    /// `autonumber` that said nothing may count (dsl::SourceUpdate::model).
    struct SetViewOf {
        ViewId view;
        std::optional<ElementId> scope;
        std::optional<ElementId> scenario;
        bool operator==(const SetViewOf&) const = default;
    };
    /// Whether view `view`, of a scenario, numbers its messages.
    struct SetAutonumber {
        ViewId view;
        bool autonumber = false;
        bool operator==(const SetAutonumber&) const = default;
    };
    struct AddHint {
        ViewId view;
        LayoutHint hint;
        /// Position in the view's hint list; appends when absent.
        std::optional<std::size_t> index;
        bool operator==(const AddHint&) const = default;
    };
    struct RemoveHint {
        ViewId view;
        std::size_t index = 0;
        bool operator==(const RemoveHint&) const = default;
    };
    /// Rewrites one hint where it stands (a canvas resize or a dragged bend point).
    struct ReplaceHint {
        ViewId view;
        std::size_t index = 0;
        LayoutHint hint;
        bool operator==(const ReplaceHint&) const = default;
    };
    /// Adds a note, text, box or legend to a view.
    struct AddDecoration {
        ViewId view;
        Decoration decoration;
        /// Position in the view's decoration list; appends when absent.
        std::optional<std::size_t> index;
        bool operator==(const AddDecoration&) const = default;
    };
    /// Removes one of a view's notes, texts, boxes or legends.
    struct RemoveDecoration {
        ViewId view;
        std::size_t index = 0;
        bool operator==(const RemoveDecoration&) const = default;
    };
    /// Rewrites one decoration where it stands (a note dragged to where it is pinned `at`).
    struct ReplaceDecoration {
        ViewId view;
        std::size_t index = 0;
        Decoration decoration;
        bool operator==(const ReplaceDecoration&) const = default;
    };
    /// Adds an `import` of a library; the alias must be free.
    struct UseLibrary {
        LibraryUse use;
        std::optional<std::size_t> index;
        bool operator==(const UseLibrary&) const = default;
    };
    struct UnuseLibrary {
        std::string alias;
        bool operator==(const UnuseLibrary&) const = default;
    };
    /// Adds a `style` block at `index` in `model.styles`; appends when absent.
    struct AddStyleRule {
        StyleRule rule;
        std::optional<std::size_t> index;
        bool operator==(const AddStyleRule&) const = default;
    };
    struct RemoveStyleRule {
        std::size_t index = 0;
        bool operator==(const RemoveStyleRule&) const = default;
    };
    /// Replaces the `style` block at `index`: its selector and its keys.
    struct UpdateStyleRule {
        std::size_t index = 0;
        StyleRule rule;
        bool operator==(const UpdateStyleRule&) const = default;
    };
    /// `theme name` for the document, or for one view when `view` is set; no `theme` removes the
    /// statement, so the view falls back to the document's theme and the document to `default`.
    struct SetTheme {
        std::optional<ViewId> view;
        std::optional<std::string> theme;
        bool operator==(const SetTheme&) const = default;
    };
    /// Sets the model's title and description (`model "Shop" description "…"`); a missing one is
    /// cleared.
    struct DescribeModel {
        std::optional<std::string> title;
        std::optional<std::string> description;
        bool operator==(const DescribeModel&) const = default;
    };
    /// Sets or clears a view's `notation` (`alias:name`).
    struct SetNotation {
        ViewId view;
        std::optional<std::string> notation;
        bool operator==(const SetNotation&) const = default;
    };
    /// Declares a theme (`theme brand extends dark { … }`) at `index` in `model.themes`; appends
    /// when absent. The name must be free and not a built-in theme's.
    struct AddTheme {
        ThemeDef theme;
        std::optional<std::size_t> index;
        bool operator==(const AddTheme&) const = default;
    };
    struct RemoveTheme {
        std::string name;
        bool operator==(const RemoveTheme&) const = default;
    };
    /// Replaces a declared theme's `extends`, keys and rules; its name stays.
    struct UpdateTheme {
        ThemeDef theme;
        bool operator==(const UpdateTheme&) const = default;
    };
    /// Adds a scenario. Its id is free among elements and scenarios, and its steps name elements.
    struct AddScenario {
        Scenario scenario;
        bool operator==(const AddScenario&) const = default;
    };
    /// Removes a scenario and the views that draw it.
    struct RemoveScenario {
        ElementId id;
        bool operator==(const RemoveScenario&) const = default;
    };
    /// Replaces a scenario's name and steps; its id stays.
    struct ReplaceScenario {
        Scenario scenario;
        bool operator==(const ReplaceScenario&) const = default;
    };
    /// Applied atomically: all steps or none.
    struct Batch {
        std::vector<Operation> operations;
        bool operator==(const Batch&) const;
    };

} // namespace op

struct Operation
    : std::variant<op::AddElement, op::RemoveElement, op::RenameElement, op::ChangeElementId,
          op::MoveElement, op::UpdateElement, op::AddRelationship, op::RemoveRelationship,
          op::ReconnectRelationship, op::SetRelationshipLabel, op::UpdateRelationship,
          op::RenameRelationships, op::AddGroup, op::RemoveGroup, op::AddView, op::RemoveView,
          op::RenameView, op::ReplaceView, op::SetLayout, op::SetSelectors, op::SetViewOf,
          op::SetAutonumber, op::AddHint, op::RemoveHint, op::ReplaceHint, op::AddDecoration,
          op::RemoveDecoration, op::ReplaceDecoration, op::UseLibrary, op::UnuseLibrary,
          op::AddStyleRule, op::RemoveStyleRule, op::UpdateStyleRule, op::SetTheme,
          op::DescribeModel, op::SetNotation, op::AddTheme, op::RemoveTheme, op::UpdateTheme,
          op::AddScenario, op::RemoveScenario, op::ReplaceScenario, op::Batch> {
    using variant::variant;
    bool operator==(const Operation& o) const
    {
        return static_cast<const variant&>(*this) == static_cast<const variant&>(o);
    }
};

inline bool op::Batch::operator==(const Batch& o) const { return operations == o.operations; }

struct ApplyResult {
    Model model;
    Operation inverse;
};

/// `name` or `alias:name`, each `[A-Za-z_][A-Za-z0-9_]*`: how kinds, shapes and themes are written.
bool is_qualified_name(std::string_view s);
/// Whether `s` names something of a library: `alias:name`, exactly two names (a notation).
[[nodiscard]] bool is_library_ref(std::string_view s);
/// A name written as a word, not a text: an element's (`a.b.c`) or a library's (`alias:name`).
[[nodiscard]] bool is_word_name(std::string_view s);
/// A name a line is declared with (`enrol = a -> b`), which an end or an `on` can name: one
/// `[A-Za-z_][A-Za-z0-9_]*`, unlike a derived id such as `a->b`.
bool is_line_name(std::string_view s);

/// Why a style cannot be written inline (`style "k=v;k"`), as updating an element or a
/// relationship requires (a key empty or holding `=` or `;`, a value holding `;`), or nothing.
std::optional<std::string> inline_style_problem(const Style& style);

/// Why `element` cannot be attached to what its `on` names in `model`: itself or what it
/// contains, an element that does not exist, or one attached to `element` already. Nothing when
/// it can, or when it has no `on`. Adding and updating an element refuse with this message.
std::optional<std::string> attachment_problem(const Model& model, const Element& element);

/// That `owner` can't contain other elements (dd::can_contain), so the element `inside` can't be in
/// it: what an operation, an edit and the language say of one that is.
[[nodiscard]] std::string cannot_contain(const Element& owner, std::string_view inside);

/// The first element of `model` that `id` contains: one inside it that is not a port, or one `in`
/// it. Without `library`, a kind built on a library's may be a port, so it does not count.
[[nodiscard]] const Element* contained_in(
    const Model& model, std::string_view id, const KindBaseResolver& library = { });

/// Why the element `edited` can't be `in` a group it was not in before, whose kind `library` says
/// can't contain others, or nothing. membership_problem asks the same of the kinds a model knows.
[[nodiscard]] std::optional<std::string> group_problem(
    const Model& model, const Element& edited, const KindBaseResolver& library);

/// What `membership_problem` checks the groups of: an element or a relationship.
enum class Member { Element, Line };

/// Why `member_of` cannot be the groups of the element or line `id` (`in finance europe`): a
/// group that is not an element of `model`, the element itself or what it contains (when `member`
/// is Member::Element), a port (which holds nothing), for an
/// element one whose kind can't contain others, or a group named twice. Nothing when every
/// group is fine: each can be written, by `.` and its id where nothing shorter reads back.
/// Adding and updating an element or a relationship refuse with this message.
[[nodiscard]] std::optional<std::string> membership_problem(const Model& model, std::string_view id,
    const std::vector<ElementId>& member_of, Member member);

/// Applies an operation to a copy of the model. The input is never changed.
Result<ApplyResult> apply_operation(const Model& model, const Operation& operation);

/// Whether the caller keeps the inverse. One that throws it away (the lowering, which applies an
/// operation per declaration) gets one that is only good enough to remove what was added, which
/// spares a scan of every style block per add.
enum class Inverse { Exact, Discarded };

/// Applies an operation in place and returns its inverse. On error the model is unchanged.
Result<Operation> apply_in_place(
    Model& model, const Operation& operation, Inverse inverse = Inverse::Exact);

} // namespace dd
