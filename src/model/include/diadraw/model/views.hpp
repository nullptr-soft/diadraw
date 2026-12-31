#pragma once

// View resolution, a port of packages/core/src/views.ts.

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/base/result.hpp"
#include "diadraw/base/shared_items.hpp"
#include "diadraw/base/shared_vector.hpp"
#include "diadraw/model/model.hpp"

namespace dd {

/// Which end of a line a connector stands at.
enum class ConnectorEnd { Source, Target };

/// A line a view draws as connectors (`connector "A" a -> b`): a pair, one at each end, when the
/// view shows both ends, or one off-page connector at the end it shows.
struct ResolvedConnector {
    /// The line, with its ends as the view draws them (lifted to a visible ancestor, as any line).
    Relationship relationship;
    std::string label;
    /// The ends the view shows, so the ends that get a connector: both, or one for off-page.
    bool source = true;
    bool target = true;
    /// Whether only one end is shown, so that its connector leads off the page.
    [[nodiscard]] bool off_page() const { return !source || !target; }
};

/// The elements and relationships a view shows, ready for layout.
struct ResolvedView {
    /// Its hints name elements only: the selectors of an `align` or a `pin … first` or `last` are
    /// given as the ids they pick, and a hint that picks too few to do anything is left out.
    View view;
    /// The hints with selectors as they are written, each with its index in `view.hints`, in that
    /// order: what is reported is said of these.
    std::vector<std::pair<std::size_t, LayoutHint>> written_hints;
    /// The model's own, shared with it, but for those drawn otherwise than written.
    SharedItems<Element> elements;
    SharedItems<Relationship> relationships;
    /// Groups that contain at least one visible element, outermost first.
    std::vector<Group> groups;
    /// The theme to draw with: the view's own, else the document's; the default theme when absent.
    std::optional<std::string> theme;
    /// The document's `style` blocks.
    SharedVector<StyleRule> styles;
    /// Themes the document declares.
    SharedVector<ThemeDef> themes;
    /// Kinds the document declares. The elements of those kinds come as apply_declared_kind gives
    /// them: drawn as the kind they come down to, with the declared kinds in `declared_kinds`.
    SharedVector<KindDef> kinds;
    /// The libraries the document uses, so that a kind's alias can be read as its library names it.
    std::optional<std::vector<LibraryUse>> libraries;
    /// The steps of the scenario the view draws as a sequence (`view … of login`); absent for
    /// other views, and for a scenario drawn on the boxes, whose messages are `relationships`.
    std::optional<std::vector<SequenceItem>> sequence;
    /// The lines drawn as connectors, in the order of their `connector` hints; they are not in
    /// `relationships`.
    std::vector<ResolvedConnector> connectors;
    /// The elements drawn as ports: of kind port (or a kind built on it), on an owner the view
    /// draws. A port sits on its owner's edge, so it does not make the owner a container.
    NameSet ports;

    /// Whether the view draws `id` as a port.
    [[nodiscard]] bool is_port(std::string_view id) const { return ports.contains(id); }
    /// For each element a line of the view is `in`: the end the model's lines in it share
    /// (shared_end), over all of them, so a category set draws alike whatever lines a view shows.
    std::map<ElementId, SharedEnd, std::less<>> shared_ends;
    /// Elements the view does not draw, by name, for the element facts that name them (a
    /// choreography's `party`): those resolve_view leaves out, and those a notation hides.
    std::map<ElementId, std::string, std::less<>> named_by_facts;
    /// The elements a notation draws as rows in others (draw_in_notation): the interfaces a
    /// component lists. The view shows them, though they are not in `elements`.
    std::set<ElementId, std::less<>> listed;
};

/// The elements a scenario's steps name (messages, activations, notes and refs), in the
/// order they first appear.
std::vector<ElementId> sequence_participants(const std::vector<SequenceItem>& steps);

/// The lifelines of a sequence view before any `order` hint, left to right: of the elements in
/// `drawn`, the participants the steps name, in the order they first name them, then the others
/// in `drawn`'s order. The layout, the lowering's warnings and the importers all go by this.
[[nodiscard]] std::vector<ElementId> unhinted_lifelines(
    const std::vector<SequenceItem>& steps, const std::vector<std::string_view>& drawn);
/// Whether a scenario line that starts with `word` is read as a step of that kind (`activate`,
/// `alt`, `before` …), so a message cannot be named `word`.
[[nodiscard]] bool is_step_word(std::string_view word);
/// Whether `step` is a time or duration constraint or a general ordering that names a message not
/// in `names`.
[[nodiscard]] bool is_orphan_constraint(
    const SequenceItem& step, const std::set<std::string, std::less<>>& names);
/// Drops the time and duration constraints and general orderings in `steps` (frames and
/// coregions included) that name a message not in `names`.
void drop_orphan_constraints(
    std::vector<SequenceItem>& steps, const std::set<std::string, std::less<>>& names);

/// The selector `**`: a scoped view's children, the scope itself and its neighbours.
inline constexpr std::string_view kNeighboursSelector = "**";

/// Whether a selector is `*` or `**`, the ones that name no element and no kind.
[[nodiscard]] constexpr bool is_wildcard_selector(std::string_view s)
{
    return s == "*" || s == kNeighboursSelector;
}

/// Whether an `align` or a `pin … first` or `last` picks some of its elements by kind or tag.
[[nodiscard]] bool has_selectors(const LayoutHint& hint);

/// Whether an `align` or `order` list is worth a line: two entries, or one selector, which may pick
/// several elements.
[[nodiscard]] bool can_line_up(const std::vector<Selector>& elements);

/// The elements a view holds, as resolve_view draws them.
struct ViewMembers {
    /// Every element the view draws.
    NameSet shown;
    /// Those of `shown` that are only a neighbour's parent (`include **`): drawn as an outline
    /// round it, with no lines of their own.
    NameSet outlines;
    /// Those of `shown` drawn on their owner's edge: ports of an owner drawn whole.
    NameSet ports;
    /// A kind or tag selector that does nothing: in `include` it picks nothing, else, in
    /// `exclude`, it takes nothing out.
    struct Idle {
        bool include = true;
        Selector selector;
    };
    /// Those of `include`, then of `exclude`, in order.
    std::vector<Idle> idle;
};

/// The ports of each element that has any, in model order, by the owner's id. It holds views of the
/// model's ids and points into the model.
using PortsByOwner = std::unordered_map<std::string_view, std::vector<const Element*>>;

/// Where a view with these members draws element `id`: at `id` itself or its nearest drawn
/// ancestor, as its lines are drawn. Nothing when neither is drawn, or the one that is is only an
/// outline (an outline takes no lines).
[[nodiscard]] std::optional<ElementId> drawn_at(
    const Model& model, const ViewMembers& members, const ElementId& id);

/// A line a view draws between two boxes: a relationship at its own ends, or lifted to the nearest
/// drawn ancestors of its ends (`implied`).
struct DrawnLine {
    /// Points into the model.
    const Relationship* relationship = nullptr;
    ElementId source;
    ElementId target;
    bool implied = false;
};
/// The relationships between boxes that a view with these members draws as lines, in the order
/// resolve_view draws them: direct ones (both ends shown) first, then lifted ones, the first for
/// each pair of boxes; none inside one box or to an outline, and no lifted line between a box and
/// its own ancestor. Not included: a scenario's messages, lines that end on another line, and the
/// off-page connectors resolve_view adds later. A line a `connector` hint draws is included when
/// both its ends are shown.
[[nodiscard]] std::vector<DrawnLine> drawn_lines(const Model& model, const ViewMembers& members);

/// Works out what one view of a model shows: which elements, what its selectors pick from, which
/// of them pick nothing, and the whole resolved view. It holds the model and the view, which
/// outlive it, and keeps what the model's kinds are built on (KindTable, with the library kinds of
/// `library`), so the declared kinds must stay as they are; else each call works from the model as
/// it is. Not for use from two threads at once.
class ViewResolver {
public:
    /// Prepares to resolve `view` of `model`. Both must outlive this.
    explicit ViewResolver(const Model& model, const View& view, KindBaseResolver library = { })
        : model_(model)
        , view_(view)
        , kinds_(model.kinds, std::move(library))
    {
    }
    // A temporary would dangle.
    ViewResolver(Model&&, const View&, KindBaseResolver = { }) = delete;
    ViewResolver(const Model&, View&&, KindBaseResolver = { }) = delete;

    /// What the view holds, from its include and exclude selectors.
    ///
    /// `*` means the direct children of the view's scope, or every element when the view has no
    /// scope; a kind or tag selector in `include` picks from the same elements, a kind those of
    /// every kind built on it (kind_lineage, through the declared kinds and `library`). `**` adds
    /// to `*` the scope itself and its neighbours: the elements outside it with a relationship to
    /// or from anything inside it, each with its parent as an outline; without a scope it is `*`. A
    /// view of a scenario with an empty `include` shows the participants its steps name (with one,
    /// what it picks, as any view): a sequence as lifelines, a box layout as boxes with their
    /// ports, as any element. `exclude` removes from all of that each element it picks and
    /// everything inside one, drawn or not; the view's own_elements go alone.
    [[nodiscard]] ViewMembers members() const;
    /// What `*` and the kind and tag selectors of the view pick from: the scope's direct children
    /// (as a C4 container view shows containers, not their components), or in a view of everything
    /// every element but those inside a closed one (a predefined process's definition, which a view
    /// of that element shows), in model order. A port is on its scope's edge, not in it, so a
    /// scope's ports are not among them.
    [[nodiscard]] std::vector<const Element*> selector_candidates() const;
    /// The kind or tag selectors of `include` and `exclude` that pick nothing, as `members` finds
    /// them (`idle`), without working out the whole view unless an exclude selector needs it.
    /// `candidates`, when given, is what the view's selectors pick from, and must be exactly that:
    /// selector_candidates(), in model order.
    /// `ports`, when given, must be ports_by_owner() of the same model and library.
    [[nodiscard]] std::vector<ViewMembers::Idle> idle_selectors(
        const std::vector<const Element*>* candidates = nullptr,
        const PortsByOwner* ports = nullptr) const;
    /// The model's ports by their owners, which a caller that checks many views gathers once.
    [[nodiscard]] PortsByOwner ports_by_owner() const;
    /// The view's own element (its scope) and what that is in, which `exclude` takes without what
    /// is inside them: the view is of what they hold. Views of the model's ids.
    [[nodiscard]] std::unordered_set<std::string_view> own_elements() const;
    /// The selectors of `include` that `exclude` leaves nothing of because of what it takes around
    /// what they pick: an element named inside one it takes, or a kind or tag whose every element
    /// it takes, at least one of them so. Each with (the first of) the elements it takes around
    /// them. Not one that `exclude` picks itself. `candidates` is as in idle_selectors. The keys
    /// are views of the view's selectors, and the elements are the model's.
    [[nodiscard]] std::unordered_map<std::string_view, const Element*> covered_includes(
        const std::vector<const Element*>* candidates = nullptr) const;
    /// The view resolved: see resolve_view, which fails only for a view the model lacks.
    [[nodiscard]] ResolvedView resolve() const;
    /// The model's kinds, with what they are built on.
    [[nodiscard]] const KindTable& kinds() const { return kinds_; }

private:
    /// What stands for the neighbour `e` of `scope` in a view: its owner, when it is a port (it is
    /// drawn on the owner's edge); nothing when that owner is the scope or holds it, since a port
    /// of what holds the scope is no neighbour of it.
    [[nodiscard]] const Element* neighbour_shown(const ElementId& scope, const Element& e) const;
    /// Whether `include **` brings in the scope's neighbours.
    [[nodiscard]] bool brings_neighbours() const;
    /// The scenario whose participants the view shows, drawn as a sequence or on the boxes; else
    /// null.
    [[nodiscard]] const Scenario* viewed_scenario() const;
    /// The scenario the view draws as a sequence, with a lifeline for each participant; else null.
    [[nodiscard]] const Scenario* drawn_scenario() const;
    /// Calls `visit` with each neighbour of `scope` once, in relationship order, until it returns
    /// false: each element outside the scope with a relationship to or from the scope or anything
    /// inside it. An ancestor of the scope holds it, so it is no neighbour.
    template <class Visit> void for_each_neighbour(const ElementId& scope, Visit&& visit) const;

    const Model& model_;
    const View& view_;
    KindTable kinds_;
};

/// Turns the selectors of a view's `align` and `pin … first` and `last` hints into the elements
/// they pick, each selector worked out once however many hints use it, and the hints in the order
/// they are written, so that every caller finds the same ones past a limit. The model, the kinds,
/// `members` and the hints must outlive it and stay as they are. Not for use from two threads at
/// once.
class HintNames {
public:
    /// How many elements the selectors of one view's hints may pick in all. Without a limit, a few
    /// thousand short lines that each pick a thousand elements would take gigabytes.
    /// An element counts once for each hint that picks it.
    static constexpr std::size_t kLimit = 100'000;

    /// How many elements may be looked at in all to find what the hints pick: a selector that picks
    /// nothing takes as long as one that picks all.
    static constexpr std::size_t kWork = 1'000'000;

    /// Works out what `hints`, those of a view of `model` with these members, pick.
    HintNames(const Model& model, const KindTable& kinds, const ViewMembers& members,
        const std::vector<LayoutHint>& hints);

    /// The elements a selector of the hints picks: those a layout places, at any depth, in model
    /// order. Not the ports, nor what is drawn as an outline. Null for one that was not looked for,
    /// past a limit, and for anything else, such as an element's id.
    [[nodiscard]] const std::vector<const Element*>* picked(const Selector& selector) const;
    /// The hint at `index` with the ids its selectors pick in their place, each id once; one
    /// without selectors as it is. In an `align`, a selector picks nothing inside or around another
    /// element of the line, which cannot be lined up with it. The list may be left with too few
    /// names to do anything. Null from the first hint with selectors on with which they pick more
    /// than kLimit elements, or finding them takes more than kWork.
    [[nodiscard]] const LayoutHint* named(std::size_t index) const;

private:
    /// Counts `steps` against kWork, and says whether they are within it.
    [[nodiscard]] bool within_work(std::size_t steps);
    /// `picked` for a selector, looked for the first time it is met.
    const std::vector<const Element*>& look_for(const Selector& selector);
    /// `named` for a hint with selectors.
    std::optional<LayoutHint> name(const LayoutHint& hint);
    /// Lists what the view places, all of it and by tag, the first time it is needed.
    void index();

    const Model& model_;
    const KindTable& kinds_;
    const ViewMembers& members_;
    const std::vector<LayoutHint>& hints_;
    std::unordered_map<std::size_t, LayoutHint> named_; ///< those with selectors, by index
    bool indexed_ = false;
    std::vector<const Element*> placed_;
    std::unordered_map<std::string_view, std::vector<const Element*>> by_tag_;
    std::unordered_map<Selector, std::vector<const Element*>> picked_;
    std::size_t left_ = kLimit;
    std::size_t work_ = kWork;
    bool spent_ = false; ///< past a limit
};

/// Resolves a view's include/exclude selectors against the model (ViewResolver::members).
///
/// Relationships are shown when both ends are visible; a relationship between hidden
/// descendants is shown between their nearest visible ancestors (implied, as in C4). An element
/// that is only a neighbour's outline takes no relationships. A line a `connector` hint names
/// goes to `connectors` instead: as a pair when it would be shown, and off-page when one end is
/// visible and the other has no visible ancestor. A connector for a line it can draw neither way,
/// and those of a scenario's view, are left out.
Result<ResolvedView> resolve_view(
    const Model& model, std::string_view view_id, const KindBaseResolver& library = { });

inline constexpr std::string_view kDefaultViewId = "default";

/// The model with a view for every scenario no view draws (named after the scenario, first), and
/// one implicit view of everything when it has no view of its own; the model itself when nothing
/// is missing.
Model with_default_view(const Model& model);
/// The same for a model the caller gives up: no copy when nothing is missing.
Model with_default_view(Model&& model);

} // namespace dd
