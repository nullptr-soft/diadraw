#pragma once

// A scenario drawn on the boxes: a view of a scenario whose layout is not `sequence` draws the
// scenario's participants as boxes and each message as a numbered line between them, as C4's
// dynamic diagrams do.

#include <string>
#include <vector>

#include "diadraw/model/model.hpp"
#include "diadraw/model/views.hpp"

namespace dd {

/// Whether the view draws its scenario on the boxes: it is `of` a scenario of the model and its
/// layout is a box layout, not `sequence`.
[[nodiscard]] bool draws_scenario_on_boxes(const Model& model, const View& view);

/// What a view draws of a scenario's messages on its boxes.
struct ScenarioLines {
    /// A line for each message the view draws, in step order.
    std::vector<Relationship> lines;
    /// A message with no line because the view draws neither an end nor anything round it.
    struct Undrawn {
        std::string number; ///< `3`, `4.1`
        /// Points into the scenario, valid while it is.
        const SequenceMessage* message = nullptr;
        /// The end the view does not draw (the source's when neither is drawn).
        ElementId end;
    };
    /// The messages with an end the view does not draw, in step order. A message that has no line
    /// for what it is, lost, found, through a gate, or with both ends in one box, is not listed:
    /// no view can draw it on the boxes, as no view draws a line inside one box.
    std::vector<Undrawn> undrawn;
};

/// The scenario's messages as the lines a view draws on its boxes. Each is labelled with its
/// number and text (`1. Log in`); a frame or a coregion takes one number and numbers its messages
/// under it (`2.1`, `2.2`, across all its sections). A message's ends are the boxes the view
/// draws them at (`drawn_at`, as any line's). A message has no line, and keeps its number, when
/// an end is not drawn (`undrawn`), when both ends are on one box or one end is inside the other's
/// box, or when it is lost, found or through a gate. The lines are `implied`: they are drawn from
/// the steps, not written, so the canvas cannot reconnect them. Their ids are
/// `<scenario>#<number>`, which no written line has.
[[nodiscard]] ScenarioLines scenario_message_lines(
    const Model& model, const ViewMembers& members, const Scenario& scenario);

} // namespace dd
