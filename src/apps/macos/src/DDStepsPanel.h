// The steps of the scenario the current view draws, below the properties: an outline of rows, one
// line of the language each (`user -> web "Log in"`, `alt "ok"`, `else "declined"`), indented
// inside frames and coregions (see dd::editor::scenario_steps).
//
// A row is typed into and committed with Return or by leaving it. Add puts the chosen step below
// the selected row (at the end without one); ↑ and ↓ move the selected row one line of the
// outline, into and out of frames; Remove takes it out with its steps. Each edit goes to `onEdit`
// (dd::host::Document::edit_steps); one the language refuses leaves the row as typed, with the
// reason below the rows.

#pragma once

#import <AppKit/AppKit.h>

#include <optional>
#include <string>
#include <vector>

#include "diadraw/editor/steps.hpp"

@interface DDStepsPanel : NSView
/// Makes an edit; returns why it was refused, or nothing when it applied.
@property(nonatomic, copy) std::optional<std::string> (^onEdit)(dd::editor::StepEdit edit,
                                                                 std::optional<std::size_t> row,
                                                                 const std::string& text);
/// The person picked a row (the canvas outlines its step).
@property(nonatomic, copy) void (^onChoose)(std::optional<std::size_t> row);
/// Shows a scenario's rows and Add menu; nothing hides the panel (a view of elements).
- (void)showSteps:(const std::optional<std::vector<dd::editor::StepRow>>&)rows
        templates:(const std::vector<dd::editor::StepTemplate>&)templates;
/// Selects a row (after an edit, the one the edit leaves selected); nothing selects none.
- (void)selectRow:(std::optional<std::size_t>)row;
- (std::optional<std::size_t>)selectedRow;
- (const std::vector<dd::editor::StepRow>&)rows;
/// The rows as they show: one typed into that the language refused shows what was typed.
- (std::vector<dd::editor::StepRow>)shownRows;
/// What the last edit was refused with; empty when it applied.
- (std::string)error;

// For scripted tests, each as a person would do it. NO when the panel is hidden or the row,
// template or button is not there.
/// Chooses the Add menu's template labelled `label`.
- (BOOL)addTemplate:(NSString*)label;
/// Types `text` into row `row` and presses Return.
- (BOOL)typeRow:(std::size_t)row text:(NSString*)text;
/// Presses `up`, `down` or `remove`.
- (BOOL)press:(NSString*)button;
@end
