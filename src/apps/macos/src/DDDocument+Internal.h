// What DDDocument's sources share: its instance variables and the methods one source calls in
// another. DDDocument.mm holds the session and the commands; the categories hold the window's
// widgets (DDDocument+Window.mm), the files and clouds (DDDocument+Files.mm) and the gesture
// scripts (DDDocument+Scripts.mm). Private to them.

#pragma once

#import "DDDocument.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#import "DDAddPanel.h"
#import "DDCanvasView.h"
#import "DDCloudPanel.h"
#import "DDInspector.h"
#import "DDStepsPanel.h"
#import "DDStylePanel.h"
#import "DDSyntax.h"
#import "DDTextCompletion.h"
#import "DDTextFolds.h"
#include "diadraw/base/result.hpp"
#include "host/cloud.hpp"
#include "host/document.hpp"
#include "host/settings.hpp"

namespace dd::mac {

/// Posted when the grid's preference changes, for every document's window to show it.
extern NSString* const kGridChanged;

/// Posted when the alignment guides' preference changes, for every document's canvas to follow.
extern NSString* const kGuidesChanged;

/// The step to show the grid with: the chosen size, or 0 while it is hidden.
double shown_grid_step();

} // namespace dd::mac

@interface DDDocument () <NSTextViewDelegate, DDCanvasDelegate, NSSplitViewDelegate> {
    std::unique_ptr<dd::host::Document> _doc;
    NSString* _loadedText;
    NSTextView* _textView;
    /// The fold markers beside the text.
    DDTextFolds* _folds;
    /// The completion list under the word being typed.
    DDTextCompletion* _completion;
    DDCanvasView* _canvas;
    DDInspector* _inspector;
    /// The steps of the scenario a sequence view draws, below the properties.
    DDStepsPanel* _steps;
    DDStylePanel* _stylePanel;
    /// What the panel says while several items are selected.
    NSTextField* _panelNote;
    NSScrollView* _inspectorScroll;
    /// The window's split view (text | canvas | properties) and its text side, which View › Show
    /// Text Pane and Show Properties Panel hide and show. While a side is hidden its minimum width
    /// is off, and the width it had waits for its return.
    NSSplitView* _split;
    NSScrollView* _textScroll;
    NSLayoutConstraint* _textMinWidth;
    NSLayoutConstraint* _panelMinWidth;
    CGFloat _textWidth;
    CGFloat _panelWidth;
    NSPopUpButton* _views;
    NSButton* _gridButton;
    /// Add's panel of kinds, left of the canvas, and what shows and hides it.
    DDAddPanel* _addPanel;
    /// The canvas column's constraints with the Add panel shown, and without it: a hidden panel
    /// takes no part in the layout.
    NSArray<NSLayoutConstraint*>* _addPanelShown;
    NSArray<NSLayoutConstraint*>* _addPanelHidden;
    NSButton* _addButton;
    NSTextField* _status;
    NSTimer* _timer;
    /// The indent size a test script chose (`indent`), or 0 for the user defaults'.
    int _scriptIndentSize;
    /// The Wrap Properties choice a test script chose (`wrap`), or nullptr for the user defaults'.
    const dd::host::WrapChoice* _scriptWrap;
    /// Group Statements as a test script chose it (`group-statements`), or nullopt for the user
    /// defaults'.
    std::optional<bool> _scriptGroup;
    BOOL _applying;
    /// The diagnostics as placed in the text, the status summary, and whether the status line
    /// currently shows the diagnostic under the caret instead of the summary.
    std::vector<DDMark> _marks;
    NSString* _summary;
    BOOL _showingMark;
    /// Where the document lives when it came from, or was saved to, Google Drive or OneDrive.
    std::optional<dd::host::cloud::Place> _cloud;
    /// Saves to `_cloud` one at a time.
    dd::host::cloud::Saver _cloudSaver;
    DDCloudPanel* _cloudPanel;
    dd::host::cloud::Provider _lastProvider;
}

// What the gesture scripts' shell (DDDocument+Scripts.mm) calls.
- (void)syncFromText;
- (void)syncPendingText;
- (void)refresh;
- (void)checkNotationChanged;
- (void)inspect;
- (void)addElementOfKind:(NSString*)value;
- (BOOL)addPortTo:(const std::string&)owner;
- (BOOL)addInterfaceTo:(const std::string&)owner provided:(BOOL)provided;
- (BOOL)switchInterfaceLineOf:(const std::string&)relationship;
- (void)setConnectorOf:(const std::string&)relationship
                 label:(const std::optional<std::string>&)label;
- (void)openInsideElement:(const std::string&)element;
- (void)addViewNamed:(NSString*)name;
- (void)addScenarioNamed:(NSString*)name;
- (void)renameViewTo:(NSString*)name;
- (IBAction)removeView:(id)sender;
- (void)clearCanvasNow;
- (IBAction)formatDocument:(id)sender;
- (std::size_t)caretByte;
- (void)renameElement:(const std::string&)element to:(NSString*)name;
- (void)flash:(NSString*)text sticky:(BOOL)sticky;
- (IBAction)toggleTextPane:(id)sender;
- (IBAction)toggleProperties:(id)sender;

// What the window's widgets (DDDocument+Window.mm) and the cloud (DDDocument+Files.mm) call.
- (void)loadText:(NSString*)text;
- (void)viewChosen:(id)sender;
- (void)apply:(const dd::Result<std::optional<dd::host::Change>>&)result
       before:(const std::string&)before;
- (void)change:(const std::function<dd::Result<std::optional<dd::host::Change>>()>&)run;
- (IBAction)toggleAddPanel:(id)sender;
- (void)showAddPanel:(BOOL)shown;
- (IBAction)toggleGrid:(id)sender;
- (void)gridChanged:(NSNotification*)note;
- (IBAction)toggleGuides:(id)sender;
- (void)guidesChanged:(NSNotification*)note;
@end

/// The window's widgets: its split view, the panes in it and the toolbar.
@interface DDDocument (Window)
@end

/// Opening and saving in Google Drive and OneDrive, and exporting the view.
@interface DDDocument (Files) <DDCloudPanelDelegate>
- (IBAction)showCloudStorage:(id)sender; // as DDDocument.h's (Public) declares it
/// Makes the document the diagram at `place` in a cloud, last saved as `text`.
- (void)takeCloudPlace:(const dd::host::cloud::Place&)place text:(NSString*)text;
@end

/// The document driven by the gesture scripts (DIADRAW_SCRIPT in main.mm).
@interface DDDocument (Scripts)
- (NSString*)runScript:(NSString*)script; // as DDDocument.h's (Public) declares it
- (void)mouse:(NSEventType)type
           at:(NSPoint)p
       clicks:(NSInteger)clicks
        flags:(NSEventModifierFlags)flags;
/// The document's session, asked for each time: loading a text replaces it.
- (dd::host::Document&)hostDocument;
@end
