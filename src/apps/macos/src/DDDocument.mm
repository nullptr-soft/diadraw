#import "DDDocument.h"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <objc/message.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#import "DDAddPanel.h"
#import "DDAutomation.h"
#import "DDCanvasView.h"
#import "DDCloudPanel.h"
#import "DDInspector.h"
#import "DDStepsPanel.h"
#import "DDStylePanel.h"
#import "DDSyntax.h"
#import "DDTextCompletion.h"
#import "DDTextFolds.h"
#include "diadraw/base/text.hpp"
#include "diadraw/canvas/script.hpp"
#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/model/views.hpp"
#include "host/automation_ids.hpp"
#include "host/document.hpp"
#include "host/libraries.hpp"
#include "host/settings.hpp"

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }


// The grid is the person's preference, for every document: whether it shows and its step in
// diagram units. Not in the text, which stays the drawing alone.
NSString* const kShowGrid = @"DDShowGrid";
NSString* const kGridSize = @"DDGridSize";
NSString* const kGridChanged = @"DDGridChanged";

// The toolbar's editing items, centred; Help and Give Feedback follow them at the trailing end.
NSArray<NSToolbarItemIdentifier>* const kEditingItems = @[ @"view", @"viewActions", @"grid", @"add" ];
constexpr double kDefaultGridSize = 10;

double grid_size() {
  double size = [NSUserDefaults.standardUserDefaults doubleForKey:kGridSize];
  return std::isfinite(size) && size > 0 ? size : kDefaultGridSize;
}

/// The step to show the grid with: the chosen size, or 0 while it is hidden.
double shown_grid_step() { return [NSUserDefaults.standardUserDefaults boolForKey:kShowGrid] ? grid_size() : 0; }

// Format Document's indent size, the person's preference for every document.
NSString* const kIndentSize = @"DDIndentSize";

int indent_size() {
  NSInteger size = [NSUserDefaults.standardUserDefaults integerForKey:kIndentSize];
  return size >= dd::dsl::kMinIndentSize && size <= dd::dsl::kMaxIndentSize ? static_cast<int>(size)
                                                                          : dd::dsl::kDefaultIndentSize;
}

// Format Document's Wrap Properties choice: the key of one of host::kWrapChoices.
NSString* const kFormatWrap = @"DDFormatWrap";

const dd::host::WrapChoice& wrap_choice() {
  NSString* key = [NSUserDefaults.standardUserDefaults stringForKey:kFormatWrap];
  const dd::host::WrapChoice* choice = key ? dd::host::find_wrap(key.UTF8String) : nullptr;
  return choice ? *choice : dd::host::kWrapChoices[0];
}

// Format Document's Group Statements switch, off until it is turned on.
NSString* const kFormatGroup = @"DDFormatGroup";

bool group_statements() { return [NSUserDefaults.standardUserDefaults boolForKey:kFormatGroup]; }

NSString* const kDefaultText =
    @"model {\n  user = person \"Customer\"\n  shop = system \"Shop\"\n  user -> shop \"browses\"\n}\n";

}  // namespace

/// The window's split view, with dividers that are easy to see and grab: a bar with a grip of three
/// dots in its middle, the same on every platform.
@interface DDSplitView : NSSplitView
@end

@implementation DDSplitView

- (CGFloat)dividerThickness {
  return 8;
}

- (void)drawDividerInRect:(NSRect)rect {
  NSColor* bar = [NSColor.windowBackgroundColor blendedColorWithFraction:0.03 ofColor:NSColor.labelColor];
  [(bar ?: NSColor.windowBackgroundColor) setFill];
  NSRectFill(rect);
  [NSColor.separatorColor setFill];
  // Over the bar, not instead of it: the separator colour is translucent.
  [NSBezierPath fillRect:NSMakeRect(NSMinX(rect), NSMinY(rect), 1, NSHeight(rect))];
  [NSBezierPath fillRect:NSMakeRect(NSMaxX(rect) - 1, NSMinY(rect), 1, NSHeight(rect))];
  [NSColor.secondaryLabelColor setFill];
  constexpr CGFloat kDot = 3, kGap = 4;
  for (int i = -1; i <= 1; ++i) {
    NSRect dot = NSMakeRect(NSMidX(rect) - kDot / 2, NSMidY(rect) - kDot / 2 + i * (kDot + kGap), kDot, kDot);
    [[NSBezierPath bezierPathWithOvalInRect:dot] fill];
  }
}

@end

@interface DDDocument () <NSTextViewDelegate, DDCanvasDelegate, NSSplitViewDelegate, DDCloudPanelDelegate>
/// Makes the document the diagram at `place` in a cloud, last saved as `text`.
- (void)takeCloudPlace:(const dd::host::cloud::Place&)place text:(NSString*)text;

// What the gesture scripts' shell (below the class) calls.
- (void)syncFromText;
- (void)refresh;
- (void)inspect;
- (void)addElementOfKind:(NSString*)value;
- (BOOL)addPortTo:(const std::string&)owner;
- (void)setConnectorOf:(const std::string&)relationship label:(const std::optional<std::string>&)label;
- (void)openInsideElement:(const std::string&)element;
- (void)addViewNamed:(NSString*)name;
- (void)renameViewTo:(NSString*)name;
- (IBAction)removeView:(id)sender;
- (void)clearCanvasNow;
- (IBAction)formatDocument:(id)sender;
- (std::size_t)caretByte;
- (void)renameElement:(const std::string&)element to:(NSString*)name;
- (void)flash:(NSString*)text sticky:(BOOL)sticky;
- (IBAction)toggleTextPane:(id)sender;
- (IBAction)toggleProperties:(id)sender;
- (void)mouse:(NSEventType)type at:(NSPoint)p clicks:(NSInteger)clicks flags:(NSEventModifierFlags)flags;
/// The document's session, asked for each time: loading a text replaces it.
- (dd::host::Document&)hostDocument;
@end

namespace {

/// What the gesture scripts' shell drives, which -runScript: hands it (the shell is below the
/// class, where every method of it is declared).
struct ScriptParts {
  DDDocument* document;
  DDCanvasView* canvas;
  NSTextView* text_view;
  DDTextFolds* folds;
  DDTextCompletion* completion;
  DDInspector* inspector;
  DDStylePanel* style_panel;
  DDStepsPanel* steps;
  NSScrollView* text_scroll;
  NSScrollView* inspector_scroll;
  NSTextField* status;
  /// Indent Size, Wrap Properties and Group Statements for this run, which Format Document reads.
  int* indent_size;
  const dd::host::WrapChoice** wrap;
  std::optional<bool>* group;
};

/// Runs a gesture script with the shared interpreter and returns its log.
std::string run_document_script(const ScriptParts& parts, std::string_view script);

}  // namespace

@implementation DDDocument {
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

+ (BOOL)autosavesInPlace {
  return YES;
}

// ── Reading and writing ──

- (BOOL)readFromData:(NSData*)data ofType:(NSString*)type error:(NSError**)error {
  NSString* text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
  if (!text) {
    if (error) *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileReadCorruptFileError userInfo:nil];
    return NO;
  }
  _loadedText = text;
  if (_textView) [self loadText:text];
  return YES;
}

- (NSData*)dataOfType:(NSString*)type error:(NSError**)error {
  NSString* text = _textView ? _textView.string : (_loadedText ?: self.initialText ?: @"");
  return [text dataUsingEncoding:NSUTF8StringEncoding];
}

// ── The window ──

- (void)makeWindowControllers {
  NSWindow* window = [[NSWindow alloc]
      initWithContentRect:NSMakeRect(0, 0, 1280, 800)
                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable |
                          NSWindowStyleMaskResizable
                  backing:NSBackingStoreBuffered
                    defer:NO];
  window.minSize = NSMakeSize(640, 400);
  [window center];
  window.contentView = [self buildContent];
  window.toolbar = [self buildToolbar];
  window.toolbarStyle = NSWindowToolbarStyleUnifiedCompact;
  NSWindowController* controller = [[NSWindowController alloc] initWithWindow:window];
  controller.shouldCascadeWindows = YES;
  [self addWindowController:controller];
  [self loadText:_loadedText ?: self.initialText ?: kDefaultText];
  [self gridChanged:nil];
  [NSNotificationCenter.defaultCenter addObserver:self
                                         selector:@selector(gridChanged:)
                                             name:kGridChanged
                                           object:nil];
  if (self.importReport.length) [self flash:self.importReport sticky:YES];
}

- (NSView*)buildContent {
  NSView* root = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 1280, 800)];

  NSSplitView* split = [[DDSplitView alloc] initWithFrame:NSZeroRect];
  split.vertical = YES;
  split.delegate = self;
  split.translatesAutoresizingMaskIntoConstraints = NO;

  NSScrollView* textScroll = [NSTextView scrollableTextView];
  _textView = (NSTextView*)textScroll.documentView;
  _textView.font = [NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightRegular];
  _textView.richText = NO;
  _textView.allowsUndo = YES;
  _textView.automaticQuoteSubstitutionEnabled = NO;
  _textView.automaticDashSubstitutionEnabled = NO;
  _textView.automaticTextReplacementEnabled = NO;
  _textView.automaticSpellingCorrectionEnabled = NO;
  _textView.textContainerInset = NSMakeSize(8, 8);
  // Source code: no soft wrapping, scroll sideways instead.
  textScroll.hasHorizontalScroller = YES;
  _textView.horizontallyResizable = YES;
  _textView.maxSize = NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX);
  _textView.textContainer.widthTracksTextView = NO;
  _textView.textContainer.containerSize = NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX);
  _textView.delegate = self;
  _folds = [[DDTextFolds alloc] initWithTextView:_textView];
  __weak DDDocument* weakSelf = self;
  _completion = [[DDTextCompletion alloc] initWithTextView:_textView
                                                    source:[weakSelf](std::string_view text, std::size_t caret) {
                                                      DDDocument* strongSelf = weakSelf;
                                                      if (!strongSelf || !strongSelf->_doc) return dd::complete::Result{};
                                                      return strongSelf->_doc->complete(text, caret);
                                                    }];

  NSScrollView* canvasScroll = [[NSScrollView alloc] initWithFrame:NSZeroRect];
  canvasScroll.hasVerticalScroller = YES;
  canvasScroll.hasHorizontalScroller = YES;
  canvasScroll.drawsBackground = NO;
  _canvas = [[DDCanvasView alloc] initWithFrame:NSMakeRect(0, 0, 800, 600)];
  _canvas.delegate = self;
  canvasScroll.documentView = _canvas;
  canvasScroll.translatesAutoresizingMaskIntoConstraints = NO;

  // The Add panel, hidden until Add is pressed, then left of the canvas.
  _addPanel = [[DDAddPanel alloc] initWithFrame:NSMakeRect(0, 0, kDDAddPanelWidth, 600)];
  _addPanel.translatesAutoresizingMaskIntoConstraints = NO;
  _addPanel.hidden = YES;
  NSView* canvasArea = [[NSView alloc] initWithFrame:NSZeroRect];
  [canvasArea addSubview:_addPanel];
  [canvasArea addSubview:canvasScroll];
  _addPanelShown = @[
    [_addPanel.widthAnchor constraintEqualToConstant:kDDAddPanelWidth],
    [_addPanel.leadingAnchor constraintEqualToAnchor:canvasArea.leadingAnchor],
    [_addPanel.topAnchor constraintEqualToAnchor:canvasArea.topAnchor],
    [_addPanel.bottomAnchor constraintEqualToAnchor:canvasArea.bottomAnchor],
    [canvasScroll.leadingAnchor constraintEqualToAnchor:_addPanel.trailingAnchor],
  ];
  _addPanelHidden = @[ [canvasScroll.leadingAnchor constraintEqualToAnchor:canvasArea.leadingAnchor] ];
  [NSLayoutConstraint activateConstraints:_addPanelHidden];
  [NSLayoutConstraint activateConstraints:@[
    [canvasScroll.topAnchor constraintEqualToAnchor:canvasArea.topAnchor],
    [canvasScroll.bottomAnchor constraintEqualToAnchor:canvasArea.bottomAnchor],
    [canvasScroll.trailingAnchor constraintEqualToAnchor:canvasArea.trailingAnchor],
  ]];

  // The properties panel, on the right and always there, so selecting never moves the canvas:
  // the selected element's or relationship's properties, the document's theme and styles while
  // nothing is selected, or a note while several items are.
  NSScrollView* inspectorScroll = [[NSScrollView alloc] initWithFrame:NSZeroRect];
  inspectorScroll.hasVerticalScroller = YES;
  inspectorScroll.drawsBackground = NO;
  _inspector = [[DDInspector alloc] initWithFrame:NSMakeRect(0, 0, 260, 600)];
  _inspector.translatesAutoresizingMaskIntoConstraints = NO;
  _stylePanel = [[DDStylePanel alloc] initWithFrame:NSMakeRect(0, 0, 260, 600)];
  _stylePanel.translatesAutoresizingMaskIntoConstraints = NO;
  _panelNote = [NSTextField wrappingLabelWithString:@""];
  _panelNote.translatesAutoresizingMaskIntoConstraints = NO;
  _panelNote.textColor = NSColor.secondaryLabelColor;
  _panelNote.font = [NSFont systemFontOfSize:12];
  NSView* noteBox = [[NSView alloc] initWithFrame:NSZeroRect];
  noteBox.translatesAutoresizingMaskIntoConstraints = NO;
  [noteBox addSubview:_panelNote];
  [NSLayoutConstraint activateConstraints:@[
    [_panelNote.topAnchor constraintEqualToAnchor:noteBox.topAnchor constant:12],
    [_panelNote.bottomAnchor constraintEqualToAnchor:noteBox.bottomAnchor constant:-12],
    [_panelNote.leadingAnchor constraintEqualToAnchor:noteBox.leadingAnchor constant:10],
    [_panelNote.trailingAnchor constraintEqualToAnchor:noteBox.trailingAnchor constant:-10],
  ]];
  noteBox.hidden = YES;
  _steps = [[DDStepsPanel alloc] initWithFrame:NSMakeRect(0, 0, 260, 300)];
  _steps.translatesAutoresizingMaskIntoConstraints = NO;
  NSStackView* panels = [NSStackView stackViewWithViews:@[ _inspector, _stylePanel, noteBox, _steps ]];
  panels.orientation = NSUserInterfaceLayoutOrientationVertical;
  panels.alignment = NSLayoutAttributeLeading;
  panels.spacing = 0;
  panels.translatesAutoresizingMaskIntoConstraints = NO;
  inspectorScroll.documentView = panels;
  [panels.leadingAnchor constraintEqualToAnchor:inspectorScroll.contentView.leadingAnchor].active = YES;
  [panels.trailingAnchor constraintEqualToAnchor:inspectorScroll.contentView.trailingAnchor].active = YES;
  [panels.topAnchor constraintEqualToAnchor:inspectorScroll.contentView.topAnchor].active = YES;
  [_inspector.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
  [_stylePanel.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
  [noteBox.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
  [_steps.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
  _addPanel.onChoose = ^(NSString* value) {
    [weakSelf addElementOfKind:value];
  };
  _addPanel.onClose = ^{
    [weakSelf showAddPanel:NO];
  };
  _steps.onEdit = ^std::optional<std::string>(dd::editor::StepEdit edit, std::optional<std::size_t> row,
                                              const std::string& text) {
    DDDocument* me = weakSelf;
    if (!me || !me->_doc) return std::nullopt;
    std::optional<std::size_t> selected;
    std::string before = me->_doc->text();
    auto result = me->_doc->edit_steps(edit, row, text, &selected);
    if (!result) return result.error().message;
    [me apply:result before:before];
    [me->_steps selectRow:selected];
    me->_canvas.selectedStep = selected;
    return std::nullopt;
  };
  _steps.onChoose = ^(std::optional<std::size_t> row) {
    DDDocument* me = weakSelf;
    if (me) me->_canvas.selectedStep = row;
  };
  _inspector.onStyleTag = ^(const std::string& tag) {
    DDDocument* me = weakSelf;
    if (!me) return;
    dd::editor::Selection selection = me->_canvas.selection;
    [me change:[&] { return me->_doc->set_style_tag(selection, tag); }];
  };
  _inspector.onCommit = ^(const dd::host::ElementFields& fields) {
    DDDocument* me = weakSelf;
    if (!me) return;
    std::string renamed;
    [me change:[&] { return me->_doc->update(fields, &renamed); }];
    // A new id: keep the element selected under it.
    if (renamed != fields.id) {
      me->_canvas.selection = {{renamed}, {}};
      [me inspect];
    }
  };
  _inspector.checkElement = ^std::vector<dd::editor::FieldProblem>(const dd::host::ElementFields& fields) {
    DDDocument* me = weakSelf;
    if (!me || !me->_doc) return {};
    return me->_doc->problems(fields);
  };
  _inspector.checkRelationship = ^std::vector<dd::editor::FieldProblem>(const dd::host::RelationshipFields& fields) {
    DDDocument* me = weakSelf;
    if (!me || !me->_doc) return {};
    return me->_doc->problems(fields);
  };
  _stylePanel.onCommit = ^(const dd::host::DocumentFields& fields) {
    DDDocument* me = weakSelf;
    if (!me) return;
    [me change:[&]() -> dd::Result<std::optional<dd::host::Change>> {
      auto op = dd::host::document_operation(me->_doc->session().model(), me->_doc->view(), fields);
      if (!op) return op.error();
      if (!*op) return std::optional<dd::host::Change>{};
      return me->_doc->apply(**op);
    }];
  };
  _inspector.onCommitRelationship = ^(const dd::host::RelationshipFields& fields) {
    DDDocument* me = weakSelf;
    if (!me) return;
    std::string renamed;
    [me change:[&] { return me->_doc->update(fields, &renamed); }];
    // A new name is a new id: keep the line selected under it.
    if (renamed != fields.id) {
      me->_canvas.selection = {{}, {renamed}};
      [me inspect];
    }
  };
  _inspectorScroll = inspectorScroll;
  _split = split;
  _textScroll = textScroll;

  [split addArrangedSubview:textScroll];
  [split addArrangedSubview:canvasArea];
  [split addArrangedSubview:inspectorScroll];
  [root addSubview:split];

  _status = [NSTextField labelWithString:@""];
  _status.translatesAutoresizingMaskIntoConstraints = NO;
  _status.textColor = NSColor.secondaryLabelColor;
  _status.font = [NSFont systemFontOfSize:11];
  // The ids the end-to-end tests find these by (host/automation_ids.hpp).
  namespace ids = dd::host::automation_id;
  dd::mac::set_automation_id(canvasScroll, ids::kCanvas);  // what is in sight of it
  dd::mac::set_automation_id(_textView, ids::kTextPane);
  dd::mac::set_automation_id(_status, ids::kStatus);
  dd::mac::set_group_automation_id(_inspector, ids::kInspector, @"Properties");
  dd::mac::set_group_automation_id(_stylePanel, ids::kStyles, @"Theme and styles");
  dd::mac::set_group_automation_id(_steps, ids::kSteps, @"Steps");
  _status.lineBreakMode = NSLineBreakByTruncatingTail;
  [root addSubview:_status];

  [NSLayoutConstraint activateConstraints:@[
    [split.topAnchor constraintEqualToAnchor:root.topAnchor],
    [split.leadingAnchor constraintEqualToAnchor:root.leadingAnchor],
    [split.trailingAnchor constraintEqualToAnchor:root.trailingAnchor],
    [split.bottomAnchor constraintEqualToAnchor:_status.topAnchor constant:-4],
    [_status.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:10],
    [_status.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-10],
    [_status.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-4],
  ]];
  _textMinWidth = [textScroll.widthAnchor constraintGreaterThanOrEqualToConstant:280];
  _panelMinWidth = [inspectorScroll.widthAnchor constraintGreaterThanOrEqualToConstant:240];
  _textMinWidth.active = YES;
  _panelMinWidth.active = YES;
  _textWidth = 440;
  _panelWidth = 280;
  // The panel keeps its width when the window resizes; the canvas takes the difference.
  NSLayoutConstraint* preferred = [inspectorScroll.widthAnchor constraintEqualToConstant:280];
  preferred.priority = NSLayoutPriorityDefaultLow;
  preferred.active = YES;
  [split setHoldingPriority:NSLayoutPriorityDefaultLow forSubviewAtIndex:1];
  [split setHoldingPriority:NSLayoutPriorityDefaultLow + 10 forSubviewAtIndex:2];
  [split setPosition:440 ofDividerAtIndex:0];
  return root;
}

- (NSToolbar*)buildToolbar {
  NSToolbar* toolbar = [[NSToolbar alloc] initWithIdentifier:@"DiaDrawToolbar"];
  toolbar.delegate = (id<NSToolbarDelegate>)self;
  toolbar.displayMode = NSToolbarDisplayModeIconOnly;
  // The editing items (view and its menu, grid, Add) sit together in the middle of the toolbar;
  // Help and Give Feedback stay at the trailing end.
  toolbar.centeredItemIdentifiers = [NSSet setWithArray:kEditingItems];
  return toolbar;
}

- (NSArray<NSToolbarItemIdentifier>*)toolbarDefaultItemIdentifiers:(NSToolbar*)toolbar {
  return [kEditingItems arrayByAddingObjectsFromArray:@[ NSToolbarFlexibleSpaceItemIdentifier, @"help", @"feedback" ]];
}

- (NSArray<NSToolbarItemIdentifier>*)toolbarAllowedItemIdentifiers:(NSToolbar*)toolbar {
  return [self toolbarDefaultItemIdentifiers:toolbar];
}

- (NSToolbarItem*)toolbar:(NSToolbar*)toolbar
        itemForItemIdentifier:(NSToolbarItemIdentifier)identifier
    willBeInsertedIntoToolbar:(BOOL)flag {
  NSToolbarItem* item = [[NSToolbarItem alloc] initWithItemIdentifier:identifier];
  if ([identifier isEqualToString:@"view"]) {
    _views = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 180, 24) pullsDown:NO];
    _views.target = self;
    _views.action = @selector(viewChosen:);
    dd::mac::set_automation_id(_views, dd::host::automation_id::kViews);
    item.view = _views;
    item.label = @"View";
  } else if ([identifier isEqualToString:@"viewActions"]) {
    // A pull-down beside the picker: its title is the first item (an icon), then the view actions.
    NSPopUpButton* actions = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 44, 24) pullsDown:YES];
    actions.bezelStyle = NSBezelStyleTexturedRounded;
    [actions addItemWithTitle:@""];
    actions.itemArray.firstObject.image = [NSImage imageWithSystemSymbolName:@"ellipsis.circle"
                                                    accessibilityDescription:@"View actions"];
    for (NSArray* entry in @[ @[ @"New View…", @"newView:" ], @[ @"Rename View…", @"renameView:" ],
                              @[ @"Remove View", @"removeView:" ], @[ @"Open Inside", @"openInside:" ] ]) {
      NSMenuItem* i = [[NSMenuItem alloc] initWithTitle:entry[0] action:NSSelectorFromString(entry[1]) keyEquivalent:@""];
      i.target = self;
      [actions.menu addItem:i];
    }
    actions.toolTip = @"Add, rename or remove views, or open what an element holds";
    item.view = actions;
    item.label = @"Views";
  } else if ([identifier isEqualToString:@"grid"]) {
    NSImage* image = [NSImage imageWithSystemSymbolName:@"grid" accessibilityDescription:@"Grid"];
    _gridButton = [NSButton buttonWithImage:image target:self action:@selector(toggleGrid:)];
    _gridButton.buttonType = NSButtonTypePushOnPushOff;
    _gridButton.bezelStyle = NSBezelStyleTexturedRounded;
    _gridButton.state = shown_grid_step() > 0 ? NSControlStateValueOn : NSControlStateValueOff;
    _gridButton.toolTip = @"Show the grid; dragged elements line up with it";
    item.view = _gridButton;
    item.label = @"Grid";
  } else if ([identifier isEqualToString:@"add"]) {
    // Add: shows the panel of kinds beside the canvas, where clicking one adds an element of it.
    _addButton = [NSButton buttonWithTitle:@"Add" target:self action:@selector(toggleAddPanel:)];
    _addButton.buttonType = NSButtonTypePushOnPushOff;
    _addButton.bezelStyle = NSBezelStyleTexturedRounded;
    dd::mac::set_automation_id(_addButton, dd::host::automation_id::kAdd);
    _addButton.state = _addPanel && !_addPanel.hidden ? NSControlStateValueOn : NSControlStateValueOff;
    _addButton.toolTip = @"Show the kinds of element to add, with their pictures";
    item.view = _addButton;
    item.label = @"Add";
  } else if ([identifier isEqualToString:@"help"]) {
    // Help: what the canvas does with the mouse and the keyboard. No target: the app delegate
    // answers showCanvasHelp:, as it does for the Help menu's item.
    NSImage* image = [NSImage imageWithSystemSymbolName:@"questionmark.circle" accessibilityDescription:@"Help"];
    NSButton* help = [NSButton buttonWithImage:image target:nil action:@selector(showCanvasHelp:)];
    help.bezelStyle = NSBezelStyleTexturedRounded;
    help.toolTip = @"What the canvas does with the mouse and the keyboard";
    item.view = help;
    item.label = @"Help";
  } else if ([identifier isEqualToString:@"feedback"]) {
    // Give Feedback: always in sight and one click away. No target: the app delegate answers
    // sendFeedback:, as it does for the Help menu's item.
    NSImage* image = [NSImage imageWithSystemSymbolName:@"bubble.left" accessibilityDescription:nil];
    NSButton* feedback = [NSButton buttonWithTitle:@"Give Feedback"
                                             image:image
                                            target:nil
                                            action:@selector(sendFeedback:)];
    // A push button (what buttonWithTitle: makes), so bezelColor tints it with the accent colour.
    feedback.imagePosition = NSImageLeading;
    feedback.bezelColor = NSColor.controlAccentColor;
    feedback.toolTip = @"Send an idea, a wish or anything that could be easier (opens a form on GitHub)";
    item.view = feedback;
    item.label = @"Give Feedback";
  }
  return item;
}

// ── Session ──

- (void)loadText:(NSString*)text {
  // Libraries resolve as the CLI does: lockfile, cache, built-ins, draw.io sets.
  NSString* path = self.fileURL.path ?: [NSFileManager.defaultManager.currentDirectoryPath
                                            stringByAppendingPathComponent:@"untitled.draw"];
  std::string file = path.UTF8String;
  _doc = std::make_unique<dd::host::Document>(text.UTF8String, file);
  _applying = YES;
  _textView.string = text;
  _applying = NO;
  DDColourSyntax(_textView);
  [_folds textDidChange];
  [self.undoManager removeAllActions];
  [self refresh];
}

- (BOOL)textView:(NSTextView*)view shouldChangeTextInRange:(NSRange)range replacementString:(NSString*)string {
  if (!_applying) [_completion willReplaceRange:range with:string];
  return YES;
}

- (BOOL)textView:(NSTextView*)view doCommandBySelector:(SEL)selector {
  return [_completion doCommandBySelector:selector];
}

- (void)textDidChange:(NSNotification*)note {
  DDColourSyntax(_textView);
  [_folds textDidChange];
  [_completion textChanged:_applying];
  if (_applying) return;
  [_timer invalidate];
  _timer = [NSTimer scheduledTimerWithTimeInterval:0.06
                                           repeats:NO
                                             block:^(NSTimer*) {
                                               [self syncFromText];
                                             }];
}

- (void)syncFromText {
  [_timer invalidate];  // what it would read is read now, so it must not refresh again later
  _timer = nil;
  std::string text = _textView.string.UTF8String;
  _doc->set_text(text);
  [self refresh];
}

/// The views, the canvas and the status line, from the session.
- (void)refresh {
  auto refreshed = _doc->refresh();
  const auto& views = _doc->views();
  [_views removeAllItems];
  for (const auto& view_id : views) [_views addItemWithTitle:ns("view " + view_id)];
  if (!_doc->view().empty())
    [_views selectItemAtIndex:std::find(views.begin(), views.end(), _doc->view()) - views.begin()];
  _views.enabled = views.size() > 1;  // nothing to choose between with one view
  if (refreshed.render) [_canvas showRender:*refreshed.render];
  else [_canvas clear];
  [self inspect];
  _marks = DDMarkDiagnostics(_textView, _doc->text(), _doc->session().parsed().diagnostics);
  _summary = ns(refreshed.status);
  _showingMark = NO;
  [self flash:_summary sticky:YES];
  [self showCaretDiagnostic];
}

/// The properties panel shows the one selected element or relationship, as the text has it now;
/// with nothing selected, the document's theme and styles; with several, a note saying so.
- (void)inspect {
  dd::editor::Selection selection = _canvas.selection;
  std::optional<dd::host::ElementFields> element;
  std::optional<dd::host::RelationshipFields> relationship;
  if (selection.elements.size() == 1 && selection.relationships.empty())
    element = _doc->fields(selection.elements[0]);
  else if (selection.relationships.size() == 1 && selection.elements.empty())
    relationship = _doc->relationship_fields(selection.relationships[0]);
  if (element || relationship) [_inspector setChoices:_doc->choices()];
  [_inspector showSwatches:element || relationship ? _doc->style_swatches(selection)
                                                   : std::vector<dd::editor::StyleSwatch>{}];
  if (relationship)
    [_inspector showRelationshipFields:relationship];
  else
    [_inspector showFields:element];
  std::size_t selected = selection.elements.size() + selection.relationships.size();
  std::optional<dd::host::DocumentFields> document;
  if (selected == 0) document = dd::host::document_fields(_doc->session().model(), _doc->view());
  if (document) [_stylePanel setChoices:_doc->choices()];
  [_stylePanel showFields:document];
  // A view of a scenario shows its steps below, whatever is selected.
  bool scenario = !_doc->scenario().empty();
  [_steps showSteps:scenario ? std::optional(_doc->steps()) : std::nullopt templates:_doc->step_templates()];
  bool note = !element && !relationship && !document;
  _panelNote.superview.hidden = !note;
  if (note)
    _panelNote.stringValue =
        selected > 1 ? [NSString stringWithFormat:@"%zu items selected. Select one element or "
                                                  @"relationship to edit its properties.",
                                                  selected]
                     : @"Nothing to edit here.";
}

/// The status line shows the message of the diagnostic under the caret, if there is one.
- (void)showCaretDiagnostic {
  NSUInteger caret = _textView.selectedRange.location;
  for (const auto& m : _marks)
    if (caret >= m.range.location && caret <= NSMaxRange(m.range)) {
      [self flash:[(m.error ? @"error: " : @"warning: ") stringByAppendingString:m.message] sticky:YES];
      _showingMark = YES;
      return;
    }
  if (_showingMark) [self flash:_summary sticky:YES];
  _showingMark = NO;
}

- (void)textViewDidChangeSelection:(NSNotification*)note {
  [_folds selectionDidChange];
  [_completion selectionDidChange];
  [self showCaretDiagnostic];
}

- (void)flash:(NSString*)text sticky:(BOOL)sticky {
  _status.stringValue = text ?: @"";
  _status.textColor = [text containsString:@"error"] || [text hasPrefix:@"Layout failed"] ? NSColor.systemRedColor
                                                                                          : NSColor.secondaryLabelColor;
}

- (void)viewChosen:(id)sender {
  NSInteger i = _views.indexOfSelectedItem;
  if (i >= 0 && i < (NSInteger)_doc->views().size()) _doc->choose_view(_doc->views()[i]);
  [self refresh];
}

/// Applies a session update to the text view as one undoable change.
/// Applies a document change to the text view as one undo step.
- (void)apply:(const dd::Result<std::optional<dd::host::Change>>&)result before:(const std::string&)before {
  if (!result) return [self flash:ns(result.error().message) sticky:NO];
  if (!*result) return;
  const dd::host::Change& change = **result;
  NSTextStorage* storage = _textView.textStorage;
  _applying = YES;
  [_textView breakUndoCoalescing];
  [self.undoManager beginUndoGrouping];
  // Offsets are UTF-8 in the core, UTF-16 here; the edits come last first.
  for (const auto& e : change.edits) {
    NSUInteger from = dd::utf16_offset(before, e.from), to = dd::utf16_offset(before, e.to);
    NSRange range = NSMakeRange(from, to - from);
    NSString* insert = ns(e.insert);
    if ([_textView shouldChangeTextInRange:range replacementString:insert]) {
      [storage replaceCharactersInRange:range withString:insert];
      [_textView didChangeText];
    }
  }
  [self.undoManager endUndoGrouping];
  _applying = NO;
  // Lines named for their routes stay selected under their names.
  if (!change.renamed_lines.empty())
    _canvas.selection = dd::editor::follow_line_renames(_canvas.selection, change.renamed_lines);
  [self refresh];
  if (change.note) [self flash:ns(*change.note) sticky:NO];
}

/// Runs a document gesture and applies its change.
- (void)change:(const std::function<dd::Result<std::optional<dd::host::Change>>()>&)run {
  std::string before = _doc->text();
  [self apply:run() before:before];
}

- (IBAction)toggleAddPanel:(id)sender {
  [self showAddPanel:_addPanel.hidden];
}

/// Shows or hides the Add panel, and keeps the Add button's state with it.
- (void)showAddPanel:(BOOL)shown {
  if (!shown == _addPanel.hidden) return;
  [NSLayoutConstraint deactivateConstraints:shown ? _addPanelHidden : _addPanelShown];
  [NSLayoutConstraint activateConstraints:shown ? _addPanelShown : _addPanelHidden];
  _addPanel.hidden = !shown;
  _addButton.state = shown ? NSControlStateValueOn : NSControlStateValueOff;
  if (shown) [_addPanel focusSearch];
}

/// `value` is an Add entry's (see dd::host::AddChoice): `process`, `flowchart:loop`.
- (void)addElementOfKind:(NSString*)value {
  std::string kind = value.UTF8String ?: "";
  std::string created;
  // A row (an ER attribute) goes into the one selected table (an entity).
  dd::editor::Selection selection = _canvas.selection;
  [self change:[&] { return _doc->add(kind, &created, selection); }];
  if (!created.empty()) _canvas.selection = {{created}, {}};
  [self inspect];
}

/// Edit › Add Port: a port on the element named at the text cursor or selected on the canvas.
- (IBAction)addPort:(id)sender {
  auto element = [self elementToRename];
  if (!element) {
    [self flash:@"Select one element, or put the cursor on its name, to add a port to it" sticky:NO];
    return;
  }
  [self addPortTo:*element];
}

/// Adds a port to `owner` and selects it; NO when none was added.
- (BOOL)addPortTo:(const std::string&)owner {
  std::string created;
  [self change:[&] { return _doc->add_port(owner, &created); }];
  if (created.empty()) return NO;
  _canvas.selection = {{created}, {}};
  [_canvas setNeedsDisplay:YES];
  [self inspect];
  return YES;
}

// ── Views ──

static NSString* const kNameRules = @"Letters, digits and _, not starting with a digit.";

/// Asks for a name in a sheet, starting from `initial`; `done` gets what was typed.
- (void)askName:(NSString*)title
           info:(NSString*)info
           verb:(NSString*)verb
        initial:(const std::string&)initial
           then:(void (^)(NSString*))done {
  NSAlert* alert = [[NSAlert alloc] init];
  alert.messageText = title;
  alert.informativeText = info;
  [alert addButtonWithTitle:verb];
  [alert addButtonWithTitle:@"Cancel"];
  NSTextField* field = [NSTextField textFieldWithString:ns(initial)];
  field.frame = NSMakeRect(0, 0, 260, 24);
  alert.accessoryView = field;
  alert.window.initialFirstResponder = field;
  [alert beginSheetModalForWindow:self.windowForSheet
                completionHandler:^(NSModalResponse response) {
                  if (response == NSAlertFirstButtonReturn) done(field.stringValue);
                }];
}

- (IBAction)newView:(id)sender {
  [self askName:@"New View"
           info:kNameRules
           verb:@"Add"
        initial:_doc->fresh_view()
           then:^(NSString* name) {
             [self addViewNamed:name];
           }];
}

- (IBAction)renameView:(id)sender {
  [self askName:@"Rename View"
           info:kNameRules
           verb:@"Rename"
        initial:_doc->view()
           then:^(NSString* name) {
             [self renameViewTo:name];
           }];
}

- (IBAction)removeView:(id)sender {
  [self change:[&] { return _doc->remove_view(); }];
}

/// View › Open Inside: shows what the selected element (or the one named at the cursor) holds, in
/// a view of it, adding one when there is none.
- (IBAction)openInside:(id)sender {
  auto element = [self elementToRename];
  if (!element) {
    [self flash:@"Select one element, or put the cursor on its name, to open what it holds" sticky:NO];
    return;
  }
  [self openInsideElement:*element];
}

- (void)openInsideElement:(const std::string&)element {
  std::string before = _doc->text();
  auto change = _doc->open_inside(element);
  if (change && !*change) return [self refresh];  // a view of it was there already: show it
  [self apply:change before:before];
}

// ── Clear Canvas ──

/// Edit › Clear Canvas: makes the diagram empty as one undo step, asking first when there are
/// unsaved changes.
- (IBAction)clearCanvas:(id)sender {
  [self syncPendingText];
  // Saved or untouched, undo is enough; an empty diagram has nothing to clear.
  if (!self.isDocumentEdited || _doc->text() == dd::host::Document::kEmptyText) return [self clearCanvasNow];
  NSAlert* alert = [[NSAlert alloc] init];
  alert.messageText = @"Clear the canvas?";
  alert.informativeText = ns(std::string(dd::host::Document::kClearDetail));
  NSButton* clear = [alert addButtonWithTitle:@"Clear"];
  clear.hasDestructiveAction = YES;
  clear.keyEquivalent = @"";        // no default button: Return cannot clear, Clear takes a click
  [alert addButtonWithTitle:@"Cancel"];  // keeps NSAlert's Escape for Cancel
  __weak DDDocument* weak = self;
  [alert beginSheetModalForWindow:self.windowForSheet
                completionHandler:^(NSModalResponse response) {
                  if (response == NSAlertFirstButtonReturn) [weak clearCanvasNow];
                }];
}

/// Typing still waiting for its sync goes in now (a fired one-shot timer is no longer valid).
- (void)syncPendingText {
  if (_timer.valid) [self syncFromText];
}

- (void)clearCanvasNow {
  [self syncPendingText];  // the change replaces the whole text, typing included
  [self change:[&] { return _doc->clear(); }];  // the refresh drops the selection, as nothing selected is left
}

// ── Formatting ──

/// Edit › Format Document: reindents the text with the chosen indent size, wraps it as Wrap
/// Properties says and groups its statements when Group Statements is on, as one undo step.
- (IBAction)formatDocument:(id)sender {
  const int size = _scriptIndentSize > 0 ? _scriptIndentSize : indent_size();
  const dd::dsl::FormatOptions options = dd::host::format_options(
      size, _scriptWrap ? *_scriptWrap : wrap_choice(), _scriptGroup.value_or(group_statements()));
  [self syncPendingText];  // format what is typed, not what was last read
  [self change:[&] { return _doc->format(options); }];
}

- (IBAction)chooseIndentSize:(NSMenuItem*)sender {
  [NSUserDefaults.standardUserDefaults setInteger:sender.tag forKey:kIndentSize];
}

/// Edit › Wrap Properties: the item's tag is its choice's place in host::kWrapChoices.
- (IBAction)chooseWrap:(NSMenuItem*)sender {
  const auto& choices = dd::host::kWrapChoices;
  if (sender.tag < 0 || static_cast<std::size_t>(sender.tag) >= std::size(choices)) return;
  const std::string_view key = choices[sender.tag].key;
  [NSUserDefaults.standardUserDefaults setObject:[[NSString alloc] initWithBytes:key.data()
                                                                           length:key.size()
                                                                         encoding:NSUTF8StringEncoding]
                                          forKey:kFormatWrap];
}

/// Edit › Group Statements: turns it on or off.
- (IBAction)toggleGroupStatements:(id)sender {
  [NSUserDefaults.standardUserDefaults setBool:!group_statements() forKey:kFormatGroup];
}

- (void)addViewNamed:(NSString*)name {
  std::string view_id = name.UTF8String;
  [self change:[&] { return _doc->add_view(view_id); }];
}

- (void)renameViewTo:(NSString*)name {
  std::string view_id = name.UTF8String;
  [self change:[&] { return _doc->rename_view(view_id); }];
}

// ── Renaming elements ──

/// The text cursor in UTF-8 bytes, once a text change still waiting for its sync is in, so the
/// cursor and the parse agree.
- (std::size_t)caretByte {
  [self syncPendingText];
  return dd::byte_offset(_doc->text(), _textView.selectedRange.location);
}

/// The element Rename Element… renames (see Document::element_to_rename).
- (std::optional<std::string>)elementToRename {
  if (!_doc) return std::nullopt;
  BOOL inText = self.windowForSheet.firstResponder == _textView;
  std::size_t caret = [self caretByte];
  return _doc->element_to_rename(_canvas.selection, inText, caret);
}

- (IBAction)renameElement:(id)sender {
  auto element = [self elementToRename];
  auto fields = element ? _doc->fields(*element) : std::nullopt;
  if (!fields) {
    [self flash:ns(std::string(dd::host::Document::kNothingToRename)) sticky:NO];
    return;
  }
  std::string id = *element;
  [self askName:[NSString stringWithFormat:@"Rename %@", ns(id)]
           info:[@"Every reference to it changes too. " stringByAppendingString:kNameRules]
           verb:@"Rename"
        initial:fields->local_id
           then:^(NSString* name) {
             [self renameElement:id to:name];
           }];
}

/// Renames an element and every reference to it; the selection follows.
- (void)renameElement:(const std::string&)element to:(NSString*)name {
  std::string to = name.UTF8String ?: "";
  std::string renamed;
  dd::editor::Selection selection = _canvas.selection;
  [self change:[&] { return _doc->rename_element(element, to, &renamed); }];
  if (renamed.empty() || renamed == element) return;
  _canvas.selection = _doc->follow_rename(std::move(selection), element, renamed);
  [_canvas setNeedsDisplay:YES];
  [self inspect];
}

/// The one line selected on the canvas, which Draw as Connectors… and Draw as Line draw.
- (std::optional<std::string>)selectedLine {
  return dd::host::selected_line(_canvas.selection);
}

- (IBAction)drawAsConnectors:(id)sender {
  auto line = [self selectedLine];
  if (!line) {
    [self flash:@"Select one line to draw it as connectors" sticky:NO];
    return;
  }
  std::string id = *line;
  [self askName:@"Draw as Connectors"
           info:[ns(std::string(dd::host::kConnectorLabelPrompt)) stringByAppendingString:@"."]
           verb:@"Draw"
        initial:_doc->suggested_connector_label(id)
           then:^(NSString* label) {
             [self setConnectorOf:id label:std::string(label.UTF8String ?: "")];
           }];
}

- (IBAction)drawAsLine:(id)sender {
  if (auto line = [self selectedLine]) [self setConnectorOf:*line label:std::nullopt];
}

/// Draws a line as connectors labelled `label`, or with nullopt as a line again.
- (void)setConnectorOf:(const std::string&)relationship label:(const std::optional<std::string>&)label {
  [self change:[&] { return _doc->set_connector(relationship, label); }];
}

// ── Canvas gestures ──

- (void)canvas:(DDCanvasView*)canvas didSelect:(const dd::editor::Selection&)selection {
  [self inspect];
  // One element (or only a group) selected on the canvas: show its declaration in the text.
  auto span = _doc->revealed(selection);
  if (!span) return;
  const std::string& text = _doc->text();
  NSUInteger from = dd::utf16_offset(text, span->from), to = dd::utf16_offset(text, span->to);
  NSRange range = NSMakeRange(from, to - from);
  _textView.selectedRange = range;
  [_textView scrollRangeToVisible:range];
}

- (void)canvas:(DDCanvasView*)canvas didDrop:(const std::string&)element box:(const dd::Box&)box freeform:(BOOL)freeform {
  [self change:[&] { return _doc->drop(element, box, freeform); }];
}

- (void)canvas:(DDCanvasView*)canvas didMove:(const std::vector<std::string>&)elements by:(const dd::Point&)offset {
  [self change:[&] { return _doc->move(elements, offset); }];
}

- (void)canvas:(DDCanvasView*)canvas didMoveDecoration:(std::size_t)index to:(const dd::Point&)at {
  [self change:[&] { return _doc->move_decoration(index, at); }];
}

- (void)canvas:(DDCanvasView*)canvas didResize:(const std::string&)element box:(const dd::Box&)box {
  [self change:[&] { return _doc->resize(element, box); }];
}

- (void)canvas:(DDCanvasView*)canvas didFit:(const std::string&)element {
  [self change:[&] { return _doc->fit({element}); }];
}

- (IBAction)fitToContent:(id)sender {
  std::vector<std::string> elements = _canvas.selection.elements;
  [self change:[&] { return _doc->fit(elements); }];
}

- (void)canvas:(DDCanvasView*)canvas didRotate:(const std::string&)element degrees:(double)degrees {
  [self change:[&] { return _doc->rotate(element, degrees); }];
}

- (void)canvas:(DDCanvasView*)canvas didReroute:(const std::string&)relationship
         points:(const std::vector<dd::Point>&)points {
  [self change:[&] { return _doc->reroute(relationship, points); }];
}

- (void)canvas:(DDCanvasView*)canvas
    didReparent:(const std::string&)element
           into:(const std::string&)parent
            box:(const dd::Box&)box
       freeform:(BOOL)freeform {
  std::string after;
  [self change:[&] { return _doc->reparent(element, parent, box, freeform, &after); }];
  // The element stays selected under its new id (`edge.web` for `shop.web` moved into `edge`).
  if (!after.empty()) _canvas.selection = {{after}, {}};
  [self inspect];
}

- (void)canvas:(DDCanvasView*)canvas didConnect:(const std::string&)source to:(const std::string&)target {
  [self change:[&] { return _doc->connect(source, target); }];
}

- (void)canvas:(DDCanvasView*)canvas
    didReconnect:(const std::string&)relationship
             end:(dd::editor::End)end
              to:(const std::string&)element {
  std::string after;
  [self change:[&] { return _doc->reconnect(relationship, end, element, &after); }];
  // The line stays selected under its new id (a derived id follows its endpoints).
  if (!after.empty()) _canvas.selection = {{}, {after}};
  [self inspect];
}

- (void)canvas:(DDCanvasView*)canvas didRename:(const std::string&)element to:(const std::string&)name {
  [self change:[&] { return _doc->rename(element, name); }];
}

- (void)canvas:(DDCanvasView*)canvas didRelabel:(const std::string&)relationship to:(const std::optional<std::string>&)label {
  [self change:[&] { return _doc->relabel(relationship, label); }];
}

- (void)canvas:(DDCanvasView*)canvas didDelete:(const dd::editor::Selection&)selection {
  [self change:[&] { return _doc->remove(selection); }];
}

- (void)canvas:(DDCanvasView*)canvas didSelectStep:(std::optional<std::size_t>)row {
  [_steps selectRow:row];
}

- (void)canvas:(DDCanvasView*)canvas didEditSteps:(const dd::editor::StepGesture&)gesture {
  // The step the edit made stays selected, on the canvas and in the steps panel.
  std::optional<std::size_t> selected;
  std::string before = _doc->text();
  auto result = _doc->edit_steps_on_canvas(gesture, &selected);
  [self apply:result before:before];
  if (!result || !*result) return;
  [_steps selectRow:selected];
  _canvas.selectedStep = selected;
}

- (std::optional<dd::LayoutHint>)canvas:(DDCanvasView*)canvas
                            previewDrop:(const std::string&)element
                                    box:(const dd::Box&)box
                               freeform:(BOOL)freeform {
  return _doc->preview_drop(element, box, freeform);
}

- (std::string)canvas:(DDCanvasView*)canvas nameOf:(const std::string&)element {
  return _doc->name_of(element);
}

- (std::string)canvas:(DDCanvasView*)canvas labelOf:(const std::string&)relationship {
  return _doc->label_of(relationship);
}

// ── Scripted tests ──

/// Sends a mouse event to the canvas at a point in its own coordinates.
- (void)mouse:(NSEventType)type at:(NSPoint)p clicks:(NSInteger)clicks flags:(NSEventModifierFlags)flags {
  NSWindow* window = _canvas.window;
  NSEvent* e = [NSEvent mouseEventWithType:type
                                  location:[_canvas convertPoint:p toView:nil]
                             modifierFlags:flags
                                 timestamp:NSProcessInfo.processInfo.systemUptime
                              windowNumber:window.windowNumber
                                   context:nil
                               eventNumber:0
                                clickCount:clicks
                                  pressure:1];
  if (type == NSEventTypeLeftMouseDown) [_canvas mouseDown:e];
  else if (type == NSEventTypeLeftMouseDragged) [_canvas mouseDragged:e];
  else [_canvas mouseUp:e];
}

- (dd::host::Document&)hostDocument {
  return *_doc;
}

- (NSString*)runScript:(NSString*)script {
  [self syncFromText];
  // The script never activates the app, so keystrokes meant for other apps cannot reach it; in
  // turn, focus changes must not close a field the script opened.
  _canvas.scripted = YES;
  // Scripts start without the grid, whatever the person chose; `grid <step>` shows it.
  _canvas.grid = 0;
  // Each step is its own undo group, as each gesture is its own event in real use.
  self.undoManager.groupsByEvent = NO;
  const std::string log = run_document_script(
      ScriptParts{
          .document = self,
          .canvas = _canvas,
          .text_view = _textView,
          .folds = _folds,
          .completion = _completion,
          .inspector = _inspector,
          .style_panel = _stylePanel,
          .steps = _steps,
          .text_scroll = _textScroll,
          .inspector_scroll = _inspectorScroll,
          .status = _status,
          .indent_size = &_scriptIndentSize,
          .wrap = &_scriptWrap,
          .group = &_scriptGroup,
      },
      script.UTF8String ?: "");
  self.undoManager.groupsByEvent = YES;
  _canvas.scripted = NO;
  return ns(log);
}

// ── Google Drive and OneDrive ──

- (IBAction)showCloudStorage:(id)sender {
  [self showCloud:std::nullopt message:nil];
}

- (void)showCloud:(std::optional<dd::host::cloud::Provider>)provider message:(NSString*)message {
  if (!_cloudPanel) {
    _cloudPanel = [[DDCloudPanel alloc] initWithDelegate:self];
    _lastProvider = dd::host::cloud::Provider::GoogleDrive;
  }
  const auto chosen = provider ? *provider : _cloud ? _cloud->provider : _lastProvider;
  _lastProvider = chosen;
  [_cloudPanel showOn:self.windowForSheet provider:chosen message:message];
}

- (NSString*)displayName {
  if (!_cloud) return super.displayName;
  return [NSString stringWithFormat:@"%@ (%@)", ns(dd::host::cloud::plain_name(_cloud->name)),
                                    ns(std::string(dd::host::cloud::label(_cloud->provider)))];
}

- (void)takeCloudPlace:(const dd::host::cloud::Place&)place text:(NSString*)text {
  _cloud = place;
  _lastProvider = place.provider;
  if ([_textView.string isEqualToString:text]) [self updateChangeCount:NSChangeCleared];
  for (NSWindowController* controller in self.windowControllers) [controller synchronizeWindowTitleWithDocumentName];
}

/// Saves the text to the document's place in a cloud, in the background; `done` gets whether it did.
- (void)saveToCloud:(std::function<void(bool)>)done {
  namespace cloud = dd::host::cloud;
  NSString* text = [_textView.string copy] ?: @"";
  [self flash:[NSString stringWithFormat:@"Saving to %@…", ns(std::string(cloud::label(_cloud->provider)))] sticky:NO];
  __weak DDDocument* weak = self;
  _cloudSaver.save(DDPostToMain, *_cloud, text.UTF8String ?: "", [weak, done](const cloud::SaveOutcome& outcome) {
    DDDocument* doc = weak;
    if (!doc) return;
    if (outcome.needs_sign_in) {
      // The sign-in ran out: sign in from the panel, then save again.
      [doc showCloud:outcome.place.provider message:ns(outcome.message)];
    } else {
      // Typing meanwhile, or a move to another place, keeps the document edited.
      if (outcome.ok && doc->_cloud && doc->_cloud->provider == outcome.place.provider &&
          doc->_cloud->id == outcome.place.id && std::string(doc->_textView.string.UTF8String ?: "") == outcome.text)
        [doc updateChangeCount:NSChangeCleared];
      [doc flash:ns(outcome.message) sticky:NO];
    }
    if (done) done(outcome.ok);
  });
}

- (IBAction)saveDocument:(id)sender {
  if (!_cloud) return [super saveDocument:sender];
  [self saveToCloud:nullptr];
}

// A diagram from a cloud with unsaved changes: offer to save it there, not to a file.
- (void)canCloseDocumentWithDelegate:(id)delegate shouldCloseSelector:(SEL)selector contextInfo:(void*)context {
  if (!_cloud || !self.isDocumentEdited)
    return [super canCloseDocumentWithDelegate:delegate shouldCloseSelector:selector contextInfo:context];
  __weak DDDocument* weak = self;
  std::function<void(bool)> reply = [delegate, selector, context, weak](bool close) {
    DDDocument* doc = weak;
    if (doc && delegate && selector)
      ((void (*)(id, SEL, NSDocument*, BOOL, void*))objc_msgSend)(delegate, selector, doc, close ? YES : NO, context);
  };
  NSAlert* alert = [[NSAlert alloc] init];
  alert.messageText = [NSString stringWithFormat:@"Save changes to “%@” in %@?",
                                                 ns(dd::host::cloud::plain_name(_cloud->name)),
                                                 ns(std::string(dd::host::cloud::label(_cloud->provider)))];
  alert.informativeText = @"Your changes are lost if you don't save them.";
  [alert addButtonWithTitle:@"Save"];
  [alert addButtonWithTitle:@"Cancel"];
  [alert addButtonWithTitle:@"Don't Save"];
  [alert beginSheetModalForWindow:self.windowForSheet
                completionHandler:^(NSModalResponse response) {
                  DDDocument* doc = weak;
                  if (!doc || response == NSAlertSecondButtonReturn) return reply(false);
                  if (response == NSAlertThirdButtonReturn) return reply(true);
                  [doc saveToCloud:reply];
                }];
}

- (NSString*)cloudText {
  return _textView.string ?: @"";
}

- (NSString*)cloudSuggestedName {
  if (_cloud) return ns(dd::host::cloud::plain_name(_cloud->name));
  return self.fileURL ? self.fileURL.lastPathComponent.stringByDeletingPathExtension : @"Untitled";
}

- (const dd::host::cloud::Place*)cloudEditing {
  return _cloud ? &*_cloud : nullptr;
}

- (void)cloudOpened:(const dd::host::cloud::Place&)place text:(NSString*)text {
  _lastProvider = place.provider;
  // An untouched new window takes the diagram; otherwise it opens in a window of its own, as Open
  // does.
  if (!self.fileURL && !_cloud && !self.isDocumentEdited) {
    [self loadText:text];
    [self takeCloudPlace:place text:text];
    return;
  }
  NSError* error = nil;
  DDDocument* doc = [NSDocumentController.sharedDocumentController makeUntitledDocumentOfType:@"com.diadraw.draw"
                                                                                        error:&error];
  if (!doc) return;
  doc.initialText = text;
  [NSDocumentController.sharedDocumentController addDocument:doc];
  [doc makeWindowControllers];
  [doc takeCloudPlace:place text:text];
  [doc showWindows];
}

- (void)cloudSaved:(const dd::host::cloud::Place&)place text:(NSString*)text {
  [self takeCloudPlace:place text:text];
  [self flash:[NSString stringWithFormat:@"Saved %@ in %@", ns(place.name),
                                         ns(std::string(dd::host::cloud::label(place.provider)))]
       sticky:NO];
}

- (void)cloudRenamed:(const dd::host::cloud::Place&)place {
  if (!_cloud || _cloud->provider != place.provider || _cloud->id != place.id) return;
  _cloud->name = place.name;
  for (NSWindowController* controller in self.windowControllers) [controller synchronizeWindowTitleWithDocumentName];
}

- (void)cloudRemoved:(const dd::host::cloud::Place&)place {
  if (!_cloud || _cloud->provider != place.provider || _cloud->id != place.id) return;
  // The text stays, unsaved: saving again asks where.
  _cloud.reset();
  [self updateChangeCount:NSChangeDone];
  for (NSWindowController* controller in self.windowControllers) [controller synchronizeWindowTitleWithDocumentName];
}

// ── Export ──

- (void)saveExport:(NSString*)extension data:(NSData*)data {
  NSSavePanel* panel = [NSSavePanel savePanel];
  NSString* base = self.displayName.stringByDeletingPathExtension;
  panel.nameFieldStringValue = [base stringByAppendingPathExtension:extension];
  UTType* type = [UTType typeWithFilenameExtension:extension];
  if (type) panel.allowedContentTypes = @[ type ];
  [panel beginSheetModalForWindow:self.windowControllers.firstObject.window
                completionHandler:^(NSModalResponse response) {
                  if (response == NSModalResponseOK) [data writeToURL:panel.URL atomically:YES];
                }];
}

- (void)export:(NSString*)extension result:(const dd::Result<std::string>&)result {
  if (!result) return [self flash:ns(result.error().message) sticky:NO];
  [self saveExport:extension data:[NSData dataWithBytes:result->data() length:result->size()]];
}

- (IBAction)exportSVG:(id)sender {
  [self export:@"svg" result:_doc->svg()];
}
- (IBAction)exportPNG:(id)sender {
  [self export:@"png" result:_doc->png()];
}
- (IBAction)exportPDF:(id)sender {
  [self export:@"pdf" result:_doc->pdf()];
}
- (IBAction)exportDrawio:(id)sender {
  [self export:@"drawio" result:_doc->drawio()];
}
- (IBAction)exportBPMN:(id)sender {
  [self export:@"bpmn" result:_doc->bpmn()];
}

// ── Panels ──

- (IBAction)toggleTextPane:(id)sender {
  [self showSide:_textScroll shown:_textScroll.hidden];
}

- (IBAction)toggleProperties:(id)sender {
  [self showSide:_inspectorScroll shown:_inspectorScroll.hidden];
}

/// Hides or shows one side of the split view, the text (`_textScroll`) or the properties
/// (`_inspectorScroll`); the canvas takes the room, and gives the side back the width it had.
- (void)showSide:(NSView*)side shown:(BOOL)shown {
  if (side.hidden == !shown) return;
  BOOL text = side == _textScroll;
  NSLayoutConstraint* minimum = text ? _textMinWidth : _panelMinWidth;
  if (!shown) {
    if (CGFloat width = NSWidth(side.frame); width > 0) {
      if (text)
        _textWidth = width;
      else
        _panelWidth = width;
    }
    // The keys go to the canvas, not to a view no one can see.
    NSResponder* first = side.window.firstResponder;
    if ([first isKindOfClass:NSView.class] && [(NSView*)first isDescendantOf:side])
      [side.window makeFirstResponder:_canvas];
    minimum.active = NO;  // a hidden subview is collapsed: no width to keep
    side.hidden = YES;
    _split.needsLayout = YES;  // and its divider goes (splitView:shouldHideDividerAtIndex:)
  } else {
    side.hidden = NO;
    minimum.active = YES;
    [_split layoutSubtreeIfNeeded];
    if (text)
      [_split setPosition:_textWidth ofDividerAtIndex:0];
    else
      [_split setPosition:NSWidth(_split.bounds) - _split.dividerThickness - _panelWidth ofDividerAtIndex:1];
  }
}

/// A hidden side takes its divider with it, as in the other shells. A hidden divider cannot be
/// dragged, so a side comes back only through showSide:, which restores its minimum width.
- (BOOL)splitView:(NSSplitView*)splitView shouldHideDividerAtIndex:(NSInteger)index {
  if (splitView != _split) return NO;
  return index == 0 ? _textScroll.hidden : _inspectorScroll.hidden;
}

// ── Grid ──

- (IBAction)toggleGrid:(id)sender {
  [NSUserDefaults.standardUserDefaults setBool:shown_grid_step() == 0 forKey:kShowGrid];
  [NSNotificationCenter.defaultCenter postNotificationName:kGridChanged object:nil];
}

- (IBAction)chooseGridSize:(NSMenuItem*)sender {
  [NSUserDefaults.standardUserDefaults setDouble:sender.tag forKey:kGridSize];
  // Choosing a size is asking for the grid.
  [NSUserDefaults.standardUserDefaults setBool:YES forKey:kShowGrid];
  [NSNotificationCenter.defaultCenter postNotificationName:kGridChanged object:nil];
}

- (void)gridChanged:(NSNotification*)note {
  if (_canvas.scripted) return;  // a test script sets its own grid
  _canvas.grid = shown_grid_step();
  _gridButton.state = _canvas.grid > 0 ? NSControlStateValueOn : NSControlStateValueOff;
}

- (BOOL)validateUserInterfaceItem:(id<NSValidatedUserInterfaceItem>)item {
  if (item.action == @selector(toggleTextPane:) || item.action == @selector(toggleProperties:)) {
    NSView* side = item.action == @selector(toggleTextPane:) ? _textScroll : _inspectorScroll;
    if ([(id)item isKindOfClass:NSMenuItem.class])
      ((NSMenuItem*)item).state = side.hidden ? NSControlStateValueOff : NSControlStateValueOn;
    return YES;
  }
  if (item.action == @selector(toggleGrid:)) {
    if ([(id)item isKindOfClass:NSMenuItem.class])
      ((NSMenuItem*)item).state = shown_grid_step() > 0 ? NSControlStateValueOn : NSControlStateValueOff;
    return YES;
  }
  if (item.action == @selector(fitToContent:)) return !_canvas.selection.elements.empty();
  // Rename Element… stays enabled: with nothing to rename it says how to pick an element.
  if (item.action == @selector(renameElement:) || item.action == @selector(addPort:) ||
      item.action == @selector(openInside:))
    return _doc != nullptr;
  // Draw as Connectors… stays enabled: with no line selected it says how to pick one.
  if (item.action == @selector(drawAsConnectors:)) return _doc != nullptr;
  if (item.action == @selector(drawAsLine:)) {
    auto line = _doc ? [self selectedLine] : std::nullopt;
    return line && _doc->connector_label(*line).has_value();
  }
  if (item.action == @selector(removeView:)) return _doc && _doc->views().size() > 1;  // a document keeps one view
  if (item.action == @selector(formatDocument:)) return _doc != nullptr;
  if (item.action == @selector(chooseIndentSize:)) {
    if ([(id)item isKindOfClass:NSMenuItem.class])
      ((NSMenuItem*)item).state = item.tag == indent_size() ? NSControlStateValueOn : NSControlStateValueOff;
    return YES;
  }
  if (item.action == @selector(chooseWrap:)) {
    if ([(id)item isKindOfClass:NSMenuItem.class])
      ((NSMenuItem*)item).state = item.tag >= 0 && static_cast<std::size_t>(item.tag) < std::size(dd::host::kWrapChoices) &&
                                          &dd::host::kWrapChoices[item.tag] == &wrap_choice()
                                      ? NSControlStateValueOn
                                      : NSControlStateValueOff;
    return YES;
  }
  if (item.action == @selector(toggleGroupStatements:)) {
    if ([(id)item isKindOfClass:NSMenuItem.class])
      ((NSMenuItem*)item).state = group_statements() ? NSControlStateValueOn : NSControlStateValueOff;
    return YES;
  }
  if (item.action == @selector(chooseGridSize:)) {
    if ([(id)item isKindOfClass:NSMenuItem.class])
      ((NSMenuItem*)item).state = item.tag == grid_size() ? NSControlStateValueOn : NSControlStateValueOff;
    return YES;
  }
  return [super validateUserInterfaceItem:item];
}

- (IBAction)zoomIn:(id)sender {
  _canvas.zoom = _canvas.zoom * 1.25;
}
- (IBAction)zoomOut:(id)sender {
  _canvas.zoom = _canvas.zoom / 1.25;
}
- (IBAction)zoomActual:(id)sender {
  _canvas.zoom = 1;
}
- (IBAction)zoomToFit:(id)sender {
  [_canvas zoomToFit];
}

@end

// ── Gesture scripts ──

namespace {

NSPoint ns_point(dd::draw::Point p) { return NSMakePoint(p.x, p.y); }
std::string utf8(NSString* s) { return s.UTF8String ?: ""; }

/// The modifiers as AppKit reports them: Command adds to the selection, Option places a drop by
/// its neighbours.
NSEventModifierFlags flags_of(dd::canvas::Modifiers m) {
  NSEventModifierFlags flags = 0;
  if (m.shift) flags |= NSEventModifierFlagShift;
  if (m.snap) flags |= NSEventModifierFlagOption;
  if (m.toggle) flags |= NSEventModifierFlagCommand;
  return flags;
}

/// The document window's side of the shared interpreter (diadraw/canvas/script.hpp).
class DocumentScriptShell final : public dd::canvas::CanvasScriptShell {
 public:
  explicit DocumentScriptShell(const ScriptParts& parts) : p_(parts) {}

  std::vector<std::string> views() override { return doc().views(); }
  std::string current_view() override { return doc().view(); }
  void choose_view(const std::string& id) override {
    doc().choose_view(id);
    [p_.document refresh];
  }

  void press(dd::draw::Point at, int clicks, dd::canvas::Modifiers m) override {
    [p_.document mouse:NSEventTypeLeftMouseDown at:ns_point(at) clicks:clicks flags:flags_of(m)];
  }
  void drag_to(dd::draw::Point at, dd::canvas::Modifiers m) override {
    [p_.document mouse:NSEventTypeLeftMouseDragged at:ns_point(at) clicks:1 flags:flags_of(m)];
  }
  void release(dd::draw::Point at, dd::canvas::Modifiers m) override {
    [p_.document mouse:NSEventTypeLeftMouseUp at:ns_point(at) clicks:1 flags:flags_of(m)];
  }
  bool commit_editing(const std::string& text) override { return [p_.canvas commitEditing:ns(text)]; }
  void select_all() override { [p_.canvas selectAll:nil]; }
  void delete_selection() override { [p_.canvas delete:nil]; }
  void set_grid(double step) override { p_.canvas.grid = step; }

  void undo() override {
    [p_.document.undoManager undo];
    [p_.document syncFromText];
  }
  void redo() override {
    [p_.document.undoManager redo];
    [p_.document syncFromText];
  }
  bool add_element(const std::string& kind) override {
    if (!dd::host::is_add_choice(kind)) return false;
    [p_.document addElementOfKind:ns(kind)];
    return true;
  }
  bool add_port(const std::string& element) override { return [p_.document addPortTo:element]; }
  std::string suggested_connector_label(const std::string& relationship) override {
    return doc().suggested_connector_label(relationship);
  }
  void set_connector(const std::string& relationship, const std::optional<std::string>& label) override {
    [p_.document setConnectorOf:relationship label:label];
  }
  void open_inside(const std::string& element) override { [p_.document openInsideElement:element]; }
  void new_view(const std::string& name) override { [p_.document addViewNamed:ns(name)]; }
  void rename_view(const std::string& name) override { [p_.document renameViewTo:ns(name)]; }
  void remove_view() override { [p_.document removeView:nil]; }
  void clear_canvas() override { [p_.document clearCanvasNow]; }
  std::optional<std::string> element_at_caret() override { return or_say_why(doc().element_at([p_.document caretByte])); }
  std::optional<std::string> selected_element_to_rename() override {
    return or_say_why(doc().element_to_rename(canvas().selection(), false, dd::host::Document::kNoCaret));
  }
  void rename_element(const std::string& element, const std::string& name) override {
    [p_.document renameElement:element to:ns(name)];
  }
  void format_text() override { [p_.document formatDocument:nil]; }
  bool set_indent(int size) override {
    if (std::ranges::find(dd::host::kIndentSizes, size) == std::end(dd::host::kIndentSizes)) return false;
    *p_.indent_size = size;
    return true;
  }
  bool set_wrap(const std::string& choice) override {
    const dd::host::WrapChoice* wrap = dd::host::find_wrap(choice);
    if (!wrap) return false;
    *p_.wrap = wrap;
    return true;
  }
  void set_group(bool group) override { *p_.group = group; }

  bool type_line(const std::string& line) override {
    NSTextView* text = p_.text_view;
    const std::string before = this->text();
    NSString* typed = [ns(line) stringByAppendingString:@"\n"];
    NSRange end = NSMakeRange(text.string.length, 0);
    [p_.document.undoManager beginUndoGrouping];
    if ([text shouldChangeTextInRange:end replacementString:typed]) {
      [text.textStorage replaceCharactersInRange:end withString:typed];
      [text didChangeText];
    }
    [p_.document.undoManager endUndoGrouping];
    [p_.document syncFromText];
    return this->text() != before;
  }
  /// The column in UTF-16 units, as AppKit's text counts.
  void place_caret(int line, int column) override {
    NSString* text = p_.text_view.string;
    NSUInteger at = 0;
    for (int l = 1; l < line && at < text.length; ++l) {
      NSRange nl = [text rangeOfString:@"\n" options:0 range:NSMakeRange(at, text.length - at)];
      at = nl.location == NSNotFound ? text.length : NSMaxRange(nl);
    }
    at = MIN(at + static_cast<NSUInteger>(column - 1), text.length);
    [p_.canvas.window makeFirstResponder:p_.text_view];
    p_.text_view.selectedRange = NSMakeRange(at, 0);
  }
  bool type_keys(const std::string& keys) override {
    NSTextView* text = p_.text_view;
    [p_.canvas.window makeFirstResponder:text];
    NSString* typed = ns(keys);
    // One key at a time, as the keyboard types them (a character beyond the BMP is one key).
    for (NSUInteger at = 0; at < typed.length;) {
      NSRange key = [typed rangeOfComposedCharacterSequenceAtIndex:at];
      [text insertText:[typed substringWithRange:key] replacementRange:text.selectedRange];
      at = NSMaxRange(key);
    }
    return true;
  }
  bool press_text_key(const std::string& key) override {
    static const std::pair<const char*, SEL> kKeys[] = {
        {"up", @selector(moveUp:)},          {"down", @selector(moveDown:)},
        {"pageup", @selector(scrollPageUp:)}, {"pagedown", @selector(scrollPageDown:)},
        {"enter", @selector(insertNewline:)}, {"tab", @selector(insertTab:)},
        {"escape", @selector(cancelOperation:)}, {"complete", @selector(complete:)}};
    const auto* found = std::ranges::find_if(kKeys, [&](const auto& k) { return key == k.first; });
    if (found == std::end(kKeys)) return false;
    [p_.canvas.window makeFirstResponder:p_.text_view];
    [p_.text_view doCommandBySelector:found->second];  // the delegate's list first, as a key press
    return true;
  }
  dd::canvas::CompletionList completions() override { return [p_.completion list]; }
  std::vector<dd::canvas::FoldMarker> folds() override {
    std::vector<dd::canvas::FoldMarker> markers;
    for (const auto& m : [p_.folds foldMarkers])
      markers.push_back({.line = static_cast<int>(m.line), .folded = m.folded});
    return markers;
  }
  bool toggle_fold(int line) override { return [p_.folds toggleLine:line]; }

  bool inspecting() override { return !p_.inspector.hidden; }
  bool set_inspector_field(const std::string& field, const std::string& value) override {
    return [p_.inspector setField:ns(field) to:ns(value)];
  }
  bool type_inspector_field(const std::string& field, const std::string& value) override {
    return [p_.inspector enterField:ns(field) to:ns(value)];
  }
  std::vector<dd::editor::FieldProblem> invalid_fields() override { return [p_.inspector invalidFields]; }
  bool click_swatch(const std::string& tag) override { return [p_.inspector clickSwatch:ns(tag)]; }
  bool set_style_field(const std::string& field, const std::string& value) override {
    return [p_.style_panel setField:ns(field) to:ns(value)];
  }

  std::vector<dd::editor::StepRow> step_rows() override { return [p_.steps shownRows]; }
  std::optional<std::size_t> selected_step() override { return [p_.steps selectedRow]; }
  std::string step_error() override { return p_.steps.error; }
  bool add_step(const std::string& label) override { return [p_.steps addTemplate:ns(label)]; }
  void select_step(std::size_t row) override { [p_.steps selectRow:row]; }
  bool type_step(std::size_t row, const std::string& text) override {
    return [p_.steps typeRow:row text:ns(text)];
  }
  bool press_step_button(const std::string& button) override { return [p_.steps press:ns(button)]; }

  void toggle_text_pane() override { [p_.document toggleTextPane:nil]; }
  void toggle_properties_panel() override { [p_.document toggleProperties:nil]; }
  bool text_pane_shown() override { return !p_.text_scroll.hidden; }
  bool properties_panel_shown() override { return !p_.inspector_scroll.hidden; }
  /// The View menu's check marks are worked out from what shows (validateMenuItem:), so they agree.
  bool panel_checks_agree() override { return true; }

  std::string text() override { return utf8(p_.text_view.string); }
  std::string status() override { return utf8(p_.status.stringValue); }

 protected:
  /// The canvas view exists from makeWindowControllers on, before any script can run.
  dd::canvas::Canvas& canvas() override { return [p_.canvas core]; }
  void redraw() override { [p_.canvas setNeedsDisplay:YES]; }
  void inspect() override { [p_.document inspect]; }

 private:
  /// Rename Element… with nothing to rename says why, as for a person.
  std::optional<std::string> or_say_why(std::optional<std::string> element) {
    if (!element) [p_.document flash:ns(std::string(dd::host::Document::kNothingToRename)) sticky:NO];
    return element;
  }
  dd::host::Document& doc() { return [p_.document hostDocument]; }

  ScriptParts p_;
};

std::string run_document_script(const ScriptParts& parts, std::string_view script) {
  DocumentScriptShell shell(parts);
  return dd::canvas::run_script(shell, script);
}

}  // namespace

