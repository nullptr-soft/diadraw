#pragma once

// What a draw.io drawing means in BPMN: the bpmn library kind and facts of a shape from draw.io's
// BPMN 2.0 palette (and its older BPMN shapes), and the kind and facts of a line from its arrow
// ends. The importer asks these and keeps the drawing's look as it was. The mapping follows
// /specs/bpmn/drawio-map.json in the project files: draw.io's BPMN keys (outline, symbol,
// taskMarker, bpmnShapeType, isLoop*, gwType, bpmnTransferType, isCollection,
// bpmnConversationType) are what the element is, so each one becomes a kind or a fact.

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "drawio_uml.hpp"

namespace dd::io::drawio_bpmn {

using drawio_uml::value_of;
using drawio_uml::Values;

/// A fact as the bpmn library declares it: its name and its value as written (`"true"` for a
/// bool). The importer turns it into the model's `Fact`.
using NamedValue = std::pair<std::string, std::string>;

/// Whether a vertex style is one of draw.io's BPMN shapes (their names start `mxgraph.bpmn`). A
/// page that has one is a BPMN page, where pools, lanes, data stores, annotations, groups and
/// envelopes are read as the bpmn library's kinds too.
[[nodiscard]] bool is_bpmn_shape(const Values& style);

/// Where a vertex sits, as far as these rules look at it.
struct Context {
    bool bpmn_page = false; // the page has a draw.io BPMN shape
    bool in_swimlane = false; // its parent is a swimlane (a pool, so this is a lane)
    bool has_children
        = false; // it holds vertices other than boundary events (an expanded sub-process)
};

/// Whether a vertex is a boundary event (draw.io's `boundInt` and `boundNonint` outlines), which
/// draw.io makes a child of its activity without the activity holding anything.
[[nodiscard]] bool is_boundary_event(const Values& style);

/// Whether a vertex is a start or an end event, which a non-BPMN drawing may borrow.
[[nodiscard]] bool is_start_or_end_event(const Values& style);

/// Whether a bpmn kind is an activity, which boundary events attach to.
[[nodiscard]] bool is_activity(std::string_view kind);

/// Whether a bpmn kind is data: a data object, input or output, or a data store.
[[nodiscard]] bool is_data(std::string_view kind);

/// Whether a vertex is a swimlane: a pool, or a lane inside one.
[[nodiscard]] bool is_swimlane(const std::vector<std::string>& names, const Values& style);

/// The start event an event sub-process's corner marker shows, which the importer creates as its
/// child: its trigger (empty for none) and whether it interrupts.
struct StartEvent {
    std::string trigger;
    bool interrupting = true;
};

/// A bpmn kind (without the library's alias: `usertask`, `boundary`) and its facts, in the order
/// the library declares them.
struct Kind {
    std::string kind;
    std::vector<NamedValue> facts;
    std::optional<StartEvent> start; // an event sub-process's start event
    bool boundary = false; // a boundary event: attached `on` the activity it sits on
    /// draw.io drew something BPMN does not define (a gateway with an event marker); the kind is
    /// the nearest one (an exclusive gateway drawn as a plain diamond) and the importer says so.
    bool approximate = false;
    /// A gateway drawn as a plain diamond (BPMN's exclusive gateway without its X), which the
    /// importer writes as `gatewayMarker 0`, as BPMN's own importer writes a hidden marker.
    bool markerless = false;
};

/// The bpmn kind a vertex draws, if any. `names` are the style's bare names (`swimlane`, `text`).
[[nodiscard]] std::optional<Kind> vertex_kind(
    const std::vector<std::string>& names, const Values& style, const Context& context);

/// A data object's label split into its name and its state: `Order [approved]` is
/// {"Order", "approved"}. No trailing bracket is no state.
[[nodiscard]] std::pair<std::string, std::optional<std::string>> split_state(
    std::string_view label);

/// One band of draw.io's choreography container: its participant's name, and whether it is the
/// grey band of a participant that does not initiate.
struct Band {
    std::string participant;
    bool grey = false;
};

/// A choreography activity from draw.io's container of bands around a task: the container's style,
/// the inner task's style and the bands from top to bottom. The participants are named in band
/// order and the initiator is the white band; the importer resolves the names to pools.
struct Choreography {
    Kind kind; // choreographytask, subchoreography or callchoreography, with loop and calls
    std::vector<std::string> participants;
    std::optional<std::string> initiator;
};

/// Whether a container is draw.io's choreography activity: a stack layout holding a
/// `mxgraph.bpmn.task2` and `mxgraph.basic.rect` bands.
[[nodiscard]] bool is_choreography(
    const Values& container, const std::vector<const Values*>& children);

/// Reads that container as a choreography activity.
[[nodiscard]] Choreography choreography(
    const Values& container, const Values& task, const std::vector<Band>& bands);

/// What a line means: its bpmn kind (empty for a sequence flow, a plain `->`) and its facts.
/// `notation_start` says the line's start end is notation (a message flow's oval, a condition's
/// mini-diamond, a default flow's slash), not an arrowhead: the line does not run both ways.
struct Line {
    std::string kind;
    std::vector<NamedValue> facts;
    bool reversed = false; // an association drawn with its arrow at the source
    bool notation_start = false;
};

/// The bpmn kind of a line between two vertices of the given bpmn kinds (empty for an end that is
/// none), on a BPMN page. `label` is the line's text, which a conditional flow keeps as its
/// condition.
[[nodiscard]] Line line_kind(
    const Values& style, std::string_view label, std::string_view source, std::string_view target);

} // namespace dd::io::drawio_bpmn
