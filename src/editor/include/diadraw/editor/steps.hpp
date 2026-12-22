#pragma once

// Editing a scenario's steps from an app's steps panel, one row per step.
//
// The panel shows a scenario's steps as an outline: each row is one line of the DSL, as `print`
// writes it (`user -> web "Log in"`, `alt "card ok"`, `else "declined"`, `coregion over web`),
// indented by how deep it sits in frames and coregions. An edit changes those lines and reads the
// scenario back from them, so every step form the language has can be added and changed, and the
// language's own checks say what is wrong with a typed step.
//
// The edit is then made to the text's own lines of the scenario: only the lines it is about
// change, and comments, blank lines and the spelling of the other steps stay. When the text does
// not lay the scenario out one step per line (a frame on one line, a block comment), the
// declaration is printed afresh instead, and the update says so (`minimal` false).

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/result.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/model/model.hpp"

namespace dd::editor {

/// One row of a scenario's steps panel.
struct StepRow {
  enum class Kind {
    Step,      ///< a message, activation, note, constraint, … : one line
    Frame,     ///< `alt "card ok"`: a frame and its first section; its steps are the rows below it
    Section,   ///< `else "declined"`: a frame's further section
    Coregion,  ///< `coregion over web`: its steps are the rows below it
  };
  Kind kind = Kind::Step;
  /// How deep it is: 0 for the scenario's own steps, one more inside each frame or coregion.
  int depth = 0;
  /// The row as one line of the DSL, without braces or indentation.
  std::string text;
  /// Whether Move Up and Move Down can move it: every row but a section, while there is a line to
  /// move past. A move goes one line of the outline at a time, so it enters and leaves frames.
  bool can_move_up = false;
  bool can_move_down = false;
  bool operator==(const StepRow&) const = default;
};

/// The rows of scenario `id`'s steps, top to bottom; empty when there is no such scenario or it has
/// no steps. Element names are written as the scenario's steps write them (dsl::step_name).
[[nodiscard]] std::vector<StepRow> scenario_steps(const Model& model, std::string_view id);

/// What a steps panel does to its rows.
enum class StepEdit {
  /// Adds `text` as a new row below `row` (at the end without one). A frame's operator or
  /// `coregion` opens an empty block; `else` starts a further section of the frame it is in.
  Insert,
  /// Sets the row's text. A frame stays a frame, a section a section and a coregion a coregion;
  /// their steps stay.
  Replace,
  /// Removes the row; a frame, section or coregion goes with its steps.
  Remove,
  /// Moves the row, with its steps, one line up or down the outline.
  MoveUp,
  MoveDown,
};

/// A step edit's result.
struct StepChange {
  /// The text with the edit made.
  dsl::SourceUpdate update;
  /// The row to select afterwards: the added, changed or moved one, or the one now where a
  /// removed row was; nothing when no rows are left.
  std::optional<std::size_t> row;
};

/// Makes `edit` on row `row` of scenario `id` in `source` (`parsed` is its parse). `text` is what
/// Insert and Replace write: one step on one line. An error that says why when the row does not
/// exist, the text is not one line, the scenario's text has an error already, or the scenario would
/// not read back without errors (the language's own message, such as an unknown participant).
/// Nothing when the scenario stays as it is (the same text, or a row that cannot move that way).
[[nodiscard]] Result<std::optional<StepChange>> edit_scenario_steps(std::string_view source,
                                                                    const dsl::ParseResult& parsed,
                                                                    std::string_view id, StepEdit edit,
                                                                    std::optional<std::size_t> row,
                                                                    std::string_view text = {});

// Editing a scenario from a sequence view's canvas. Lines and gaps are counted as
// SequenceGeometry::lines and ::gaps count them (StepLine): the scenario's printed lines without
// its head and closing brace, and the places between them.

/// Moves line `line` of scenario `id` to gap `gap`, as can_move_step_line allows: a step, or a frame
/// or coregion with its steps; a frame's section line among its frame's steps; a closing brace,
/// so its block takes in the steps below it or lets go of its last ones. Nothing when it stays
/// where it is; an error that says why for a gap it cannot go to. The row selected afterwards is
/// the moved one's (a brace's block's).
[[nodiscard]] Result<std::optional<StepChange>> move_scenario_line(std::string_view source,
                                                                   const dsl::ParseResult& parsed,
                                                                   std::string_view id, std::size_t line,
                                                                   std::size_t gap);

/// Adds `text`, one step, at gap `gap` of scenario `id`; an error as for StepEdit::Insert.
[[nodiscard]] Result<std::optional<StepChange>> insert_scenario_step(std::string_view source,
                                                                     const dsl::ParseResult& parsed,
                                                                     std::string_view id, std::size_t gap,
                                                                     std::string_view text);

/// Puts an end of the message on row `row` of scenario `id` on participant `element`'s lifeline:
/// its sender with `source_end`, else its receiver. A lost, found or gate end becomes the
/// lifeline. Nothing when it is there already; an error when the row is not a message or the
/// scenario would not read back (the language's own message).
[[nodiscard]] Result<std::optional<StepChange>> reconnect_scenario_message(std::string_view source,
                                                                           const dsl::ParseResult& parsed,
                                                                           std::string_view id, std::size_t row,
                                                                           bool source_end, const ElementId& element);

/// The message a canvas adds when a line is drawn from one lifeline to another:
/// `user -> web "message"`, naming them as scenario `id`'s steps do.
[[nodiscard]] std::string message_step(const Model& model, std::string_view id, const ElementId& from,
                                       const ElementId& to);

/// What a sequence view's canvas does to its scenario's steps.
struct StepGesture {
  enum class Kind {
    Move,       ///< line `line` dragged to gap `gap` (move_scenario_line)
    Add,        ///< a message drawn from lifeline `from` to lifeline `to` at gap `gap`
    Reconnect,  ///< an end of the message on row `row` dropped on lifeline `to` (`source_end`: its sender)
    Remove,     ///< row `row` deleted
  };
  Kind kind = Kind::Move;
  std::size_t line = 0;
  std::size_t gap = 0;
  std::size_t row = 0;
  bool source_end = false;
  ElementId from = {};
  ElementId to = {};
  bool operator==(const StepGesture&) const = default;
};

/// Makes `gesture` on scenario `id`: one of the edits above, or StepEdit::Remove.
[[nodiscard]] Result<std::optional<StepChange>> edit_scenario_on_canvas(std::string_view source,
                                                                        const dsl::ParseResult& parsed,
                                                                        std::string_view id,
                                                                        const StepGesture& gesture);

/// One choice of a steps panel's Add menu.
struct StepTemplate {
  /// What the menu says: `Message`, `Reply`, `Create`, `alt frame`, …
  std::string label;
  /// The step it adds, naming the scenario's own participants (`user -> web "message"`).
  std::string text;
  bool operator==(const StepTemplate&) const = default;
};

/// The Add menu of scenario `id`: one template per step form, in the order of
/// docs/dsl/views-and-scenarios.md.
[[nodiscard]] std::vector<StepTemplate> step_templates(const Model& model, std::string_view id);

}  // namespace dd::editor
