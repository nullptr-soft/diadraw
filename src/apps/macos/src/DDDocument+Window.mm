// DDDocument's window: the split view with the text, the canvas and the properties, the panes in
// it, and the toolbar.

#import "DDDocument+Internal.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#import "DDAutomation.h"
#include "host/automation_ids.hpp"
#include "host/commands.hpp"

namespace {

// The toolbar's editing items, centred; Help and Give Feedback follow them at the trailing end.
NSArray<NSToolbarItemIdentifier>* const kEditingItems =
    @[ @"view", @"viewActions", @"grid", @"add" ];

NSString* const kDefaultText = @"model {\n  user = person \"Customer\"\n  shop = system \"Shop\"\n "
                               @" user -> shop \"browses\"\n}\n";

} // namespace

using dd::mac::kGridChanged;
using dd::mac::kGuidesChanged;
using dd::mac::shown_grid_step;

/// The window's split view, with dividers that are easy to see and grab: a bar with a grip of three
/// dots in its middle, the same on every platform.
@interface DDSplitView : NSSplitView
@end

@implementation DDSplitView

- (CGFloat)dividerThickness
{
    return 8;
}

- (void)drawDividerInRect:(NSRect)rect
{
    NSColor* bar = [NSColor.windowBackgroundColor blendedColorWithFraction:0.03
                                                                   ofColor:NSColor.labelColor];
    [(bar ?: NSColor.windowBackgroundColor) setFill];
    NSRectFill(rect);
    [NSColor.separatorColor setFill];
    // Over the bar, not instead of it: the separator colour is translucent.
    [NSBezierPath fillRect:NSMakeRect(NSMinX(rect), NSMinY(rect), 1, NSHeight(rect))];
    [NSBezierPath fillRect:NSMakeRect(NSMaxX(rect) - 1, NSMinY(rect), 1, NSHeight(rect))];
    [NSColor.secondaryLabelColor setFill];
    constexpr CGFloat kDot = 3, kGap = 4;
    for (int i = -1; i <= 1; ++i) {
        NSRect dot = NSMakeRect(
            NSMidX(rect) - kDot / 2, NSMidY(rect) - kDot / 2 + i * (kDot + kGap), kDot, kDot);
        [[NSBezierPath bezierPathWithOvalInRect:dot] fill];
    }
}

@end

@implementation DDDocument (Window)

// ── The window ──

- (void)makeWindowControllers
{
    NSWindow* window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1280, 800)
                                                   styleMask:NSWindowStyleMaskTitled
        | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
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
    [self guidesChanged:nil];
    [NSNotificationCenter.defaultCenter addObserver:self
                                           selector:@selector(guidesChanged:)
                                               name:kGuidesChanged
                                             object:nil];
    if (self.importReport.length) {
        [self flash:self.importReport sticky:YES];
    }
}

- (NSView*)buildContent
{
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
    _completion = [[DDTextCompletion alloc]
        initWithTextView:_textView
                  source:[weakSelf](std::string_view text, std::size_t caret) {
                      DDDocument* strongSelf = weakSelf;
                      if (!strongSelf || !strongSelf->_doc) {
                          return dd::complete::Result { };
                      }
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
    _addPanelHidden =
        @[ [canvasScroll.leadingAnchor constraintEqualToAnchor:canvasArea.leadingAnchor] ];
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
    NSStackView* panels =
        [NSStackView stackViewWithViews:@[ _inspector, _stylePanel, noteBox, _steps ]];
    panels.orientation = NSUserInterfaceLayoutOrientationVertical;
    panels.alignment = NSLayoutAttributeLeading;
    panels.spacing = 0;
    panels.translatesAutoresizingMaskIntoConstraints = NO;
    inspectorScroll.documentView = panels;
    [panels.leadingAnchor constraintEqualToAnchor:inspectorScroll.contentView.leadingAnchor].active
        = YES;
    [panels.trailingAnchor constraintEqualToAnchor:inspectorScroll.contentView.trailingAnchor]
        .active = YES;
    [panels.topAnchor constraintEqualToAnchor:inspectorScroll.contentView.topAnchor].active = YES;
    [_inspector.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
    [_stylePanel.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
    [noteBox.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
    [_steps.widthAnchor constraintEqualToAnchor:panels.widthAnchor].active = YES;
    _addPanel.onChoose = ^(NSString* value) { [weakSelf addElementOfKind:value]; };
    _addPanel.onClose = ^{ [weakSelf showAddPanel:NO]; };
    _steps.onEdit = ^std::optional<std::string>(
        dd::editor::StepEdit edit, std::optional<std::size_t> row, const std::string& text)
    {
        DDDocument* me = weakSelf;
        if (!me || !me->_doc) {
            return std::nullopt;
        }
        std::optional<std::size_t> selected;
        std::string before = me->_doc->text();
        auto result = me->_doc->edit_steps(edit, row, text, &selected);
        if (!result) {
            return result.error().message;
        }
        [me apply:result before:before];
        [me->_steps selectRow:selected];
        me->_canvas.selectedStep = selected;
        return std::nullopt;
    };
    _steps.onChoose = ^(std::optional<std::size_t> row) {
        DDDocument* me = weakSelf;
        if (me) {
            me->_canvas.selectedStep = row;
        }
    };
    _inspector.onStyleTag = ^(const std::string& tag) {
        DDDocument* me = weakSelf;
        if (!me) {
            return;
        }
        dd::editor::Selection selection = me->_canvas.selection;
        [me change:[&] { return me->_doc->set_style_tag(selection, tag); }];
    };
    _inspector.onCommit = ^(const dd::host::ElementFields& fields) {
        DDDocument* me = weakSelf;
        if (!me) {
            return;
        }
        std::string renamed;
        [me change:[&] { return me->_doc->update(fields, &renamed); }];
        // A new id: keep the element selected under it.
        if (renamed != fields.id) {
            me->_canvas.selection = { { renamed }, { } };
            [me inspect];
        }
    };
    _inspector.checkElement
        = ^std::vector<dd::editor::FieldProblem>(const dd::host::ElementFields& fields)
    {
        DDDocument* me = weakSelf;
        if (!me || !me->_doc) {
            return { };
        }
        return me->_doc->problems(fields);
    };
    _inspector.checkRelationship
        = ^std::vector<dd::editor::FieldProblem>(const dd::host::RelationshipFields& fields)
    {
        DDDocument* me = weakSelf;
        if (!me || !me->_doc) {
            return { };
        }
        return me->_doc->problems(fields);
    };
    _stylePanel.onCommit = ^(const dd::host::DocumentFields& fields) {
        DDDocument* me = weakSelf;
        if (!me) {
            return;
        }
        [me change:[&]() -> dd::Result<std::optional<dd::host::Change>> {
            auto op = dd::host::document_operation(
                me->_doc->session().model(), me->_doc->view(), fields);
            if (!op) {
                return op.error();
            }
            if (!*op) {
                return std::optional<dd::host::Change> { };
            }
            return me->_doc->apply(**op);
        }];
    };
    _inspector.onCommitRelationship = ^(const dd::host::RelationshipFields& fields) {
        DDDocument* me = weakSelf;
        if (!me) {
            return;
        }
        std::string renamed;
        [me change:[&] { return me->_doc->update(fields, &renamed); }];
        // A new name is a new id: keep the line selected under it.
        if (renamed != fields.id) {
            me->_canvas.selection = { { }, { renamed } };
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
    dd::mac::set_automation_id(canvasScroll, ids::kCanvas); // what is in sight of it
    dd::mac::set_automation_id(_textView, ids::kTextPane);
    dd::mac::set_automation_id(_status, ids::kStatus);
    dd::mac::set_group_automation_id(_inspector, ids::kInspector, @"Properties");
    dd::mac::set_group_automation_id(_stylePanel, ids::kStyles, @"Document");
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

- (NSToolbar*)buildToolbar
{
    NSToolbar* toolbar = [[NSToolbar alloc] initWithIdentifier:@"DiaDrawToolbar"];
    toolbar.delegate = (id<NSToolbarDelegate>)self;
    toolbar.displayMode = NSToolbarDisplayModeIconOnly;
    // The editing items (view and its menu, grid, Add) sit together in the middle of the toolbar;
    // Help and Give Feedback stay at the trailing end.
    toolbar.centeredItemIdentifiers = [NSSet setWithArray:kEditingItems];
    return toolbar;
}

- (NSArray<NSToolbarItemIdentifier>*)toolbarDefaultItemIdentifiers:(NSToolbar*)toolbar
{
    return [kEditingItems arrayByAddingObjectsFromArray:@[
        NSToolbarFlexibleSpaceItemIdentifier, @"help", @"feedback"
    ]];
}

- (NSArray<NSToolbarItemIdentifier>*)toolbarAllowedItemIdentifiers:(NSToolbar*)toolbar
{
    return [self toolbarDefaultItemIdentifiers:toolbar];
}

- (NSToolbarItem*)toolbar:(NSToolbar*)toolbar
        itemForItemIdentifier:(NSToolbarItemIdentifier)identifier
    willBeInsertedIntoToolbar:(BOOL)flag
{
    NSToolbarItem* item = [[NSToolbarItem alloc] initWithItemIdentifier:identifier];
    if ([identifier isEqualToString:@"view"]) {
        _views = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 180, 24) pullsDown:NO];
        _views.target = self;
        _views.action = @selector(viewChosen:);
        dd::mac::set_automation_id(_views, dd::host::automation_id::kViews);
        item.view = _views;
        item.label = @"View";
    } else if ([identifier isEqualToString:@"viewActions"]) {
        // A pull-down beside the picker: its title is the first item (an icon), then the view
        // actions.
        NSPopUpButton* actions = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 44, 24)
                                                            pullsDown:YES];
        actions.bezelStyle = NSBezelStyleTexturedRounded;
        [actions addItemWithTitle:@""];
        actions.itemArray.firstObject.image = [NSImage imageWithSystemSymbolName:@"ellipsis.circle"
                                                        accessibilityDescription:@"View actions"];
        for (NSArray* entry in @[
                 @[ @"New View…", @"newView:" ],
                 @[ @"New Sequence Diagram…", @"newScenario:" ],
                 @[ @"Rename View…", @"renameView:" ],
                 @[ @"Remove View", @"removeView:" ],
                 @[ @"Open Inside", @"openInside:" ],
             ]) {
            NSMenuItem* i = [[NSMenuItem alloc] initWithTitle:entry[0]
                                                       action:NSSelectorFromString(entry[1])
                                                keyEquivalent:@""];
            i.target = self;
            [actions.menu addItem:i];
        }
        actions.toolTip
            = @"Add, rename or remove views, add a sequence diagram, or open what an element holds";
        item.view = actions;
        item.label = @"Views";
    } else if ([identifier isEqualToString:@"grid"]) {
        NSImage* image = [NSImage imageWithSystemSymbolName:@"grid"
                                   accessibilityDescription:@"Grid"];
        _gridButton = [NSButton buttonWithImage:image target:self action:@selector(toggleGrid:)];
        _gridButton.buttonType = NSButtonTypePushOnPushOff;
        _gridButton.bezelStyle = NSBezelStyleTexturedRounded;
        _gridButton.state = shown_grid_step() > 0 ? NSControlStateValueOn : NSControlStateValueOff;
        _gridButton.toolTip = @"Show the grid; dragged elements line up with it";
        item.view = _gridButton;
        item.label = @"Grid";
    } else if ([identifier isEqualToString:@"add"]) {
        // Add: shows the panel of kinds beside the canvas, where clicking one adds an element of
        // it.
        _addButton = [NSButton buttonWithTitle:@"Add"
                                        target:self
                                        action:@selector(toggleAddPanel:)];
        _addButton.buttonType = NSButtonTypePushOnPushOff;
        _addButton.bezelStyle = NSBezelStyleTexturedRounded;
        dd::mac::set_automation_id(_addButton, dd::host::automation_id::kAdd);
        _addButton.state
            = _addPanel && !_addPanel.hidden ? NSControlStateValueOn : NSControlStateValueOff;
        if (const auto* add = dd::host::find_command("add-shape")) {
            auto shortcut = add->shortcut_text(dd::host::ShortcutStyle::mac);
            _addButton.toolTip = [NSString stringWithFormat:@"Add Shape (%@ on the canvas)",
                [NSString stringWithUTF8String:shortcut.c_str()]];
        }
        item.view = _addButton;
        item.label = @"Add";
    } else if ([identifier isEqualToString:@"help"]) {
        // Help: what the canvas does with the mouse and the keyboard. No target: the app delegate
        // answers showCanvasHelp:, as it does for the Help menu's item.
        NSImage* image = [NSImage imageWithSystemSymbolName:@"questionmark.circle"
                                   accessibilityDescription:@"Help"];
        NSButton* help = [NSButton buttonWithImage:image
                                            target:nil
                                            action:@selector(showCanvasHelp:)];
        help.bezelStyle = NSBezelStyleTexturedRounded;
        help.toolTip = @"What the canvas does with the mouse and the keyboard";
        item.view = help;
        item.label = @"Help";
    } else if ([identifier isEqualToString:@"feedback"]) {
        // Give Feedback: always in sight and one click away. No target: the app delegate answers
        // sendFeedback:, as it does for the Help menu's item.
        NSImage* image = [NSImage imageWithSystemSymbolName:@"bubble.left"
                                   accessibilityDescription:nil];
        NSButton* feedback = [NSButton buttonWithTitle:@"Give Feedback"
                                                 image:image
                                                target:nil
                                                action:@selector(sendFeedback:)];
        // A push button (what buttonWithTitle: makes), so bezelColor tints it with the accent
        // colour.
        feedback.imagePosition = NSImageLeading;
        feedback.bezelColor = NSColor.controlAccentColor;
        feedback.toolTip
            = @"Send an idea, a wish or anything that could be easier (opens a form on GitHub)";
        item.view = feedback;
        item.label = @"Give Feedback";
    }
    return item;
}

@end
