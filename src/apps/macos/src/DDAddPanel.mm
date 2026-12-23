#import "DDAddPanel.h"

#import "DDAutomation.h"

#include <string>

#include "DDDrawing.h"
#include "host/automation_ids.hpp"
#include "host/document.hpp"

// Three cells and their spacing, the list's insets and room for a legacy (always shown) scroller.
const CGFloat kDDAddPanelWidth = 264;

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

/// An entry's picture, in points, and the width of its button (a little wider, for the name).
constexpr CGFloat kIcon = 36, kCell = 74;
constexpr NSUInteger kColumns = 3;

/// An entry's picture, drawn by the core's renderer when AppKit draws the image (on any thread:
/// dd::host::add_choice_icon is safe there). `value` is taken by value: the block keeps a copy.
NSImage* iconImage(std::string value)
{
    return [NSImage imageWithSize:NSMakeSize(kIcon, kIcon)
                          flipped:YES
                   drawingHandler:^BOOL(NSRect) {
                       auto icon = dd::host::add_choice_icon(value, kIcon);
                       if (!icon) {
                           return NO;
                       }
                       dd::mac::paint(NSGraphicsContext.currentContext.CGContext, *icon);
                       return YES;
                   }];
}

} // namespace

/// The scrolled list, flipped so its rows start at the top.
@interface DDAddPanelList : NSView
@end

@implementation DDAddPanelList
- (BOOL)isFlipped
{
    return YES;
}
@end

@implementation DDAddPanel {
    NSSearchField* _search;
    NSStackView* _list;
    /// The pictures, by entry value, made once.
    NSMutableDictionary<NSString*, NSImage*>* _icons;
}

- (instancetype)initWithFrame:(NSRect)frame
{
    self = [super initWithFrame:frame];
    if (!self) {
        return nil;
    }
    _icons = [NSMutableDictionary dictionary];

    _search = [[NSSearchField alloc] initWithFrame:NSZeroRect];
    _search.translatesAutoresizingMaskIntoConstraints = NO;
    _search.placeholderString = @"Search kinds…";
    dd::mac::set_automation_id(_search, dd::host::automation_id::kAddSearch);
    _search.target = self;
    _search.action = @selector(searchChanged:);
    [self addSubview:_search];

    NSImage* xmark = [NSImage imageWithSystemSymbolName:@"xmark"
                               accessibilityDescription:@"Close the Add panel"];
    NSButton* close = [NSButton buttonWithImage:xmark target:self action:@selector(closePanel:)];
    close.translatesAutoresizingMaskIntoConstraints = NO;
    close.bordered = NO;
    close.toolTip = @"Close the Add panel";
    [self addSubview:close];

    NSScrollView* scroll = [[NSScrollView alloc] initWithFrame:NSZeroRect];
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    scroll.hasVerticalScroller = YES;
    scroll.drawsBackground = NO;
    DDAddPanelList* content = [[DDAddPanelList alloc] initWithFrame:NSZeroRect];
    content.translatesAutoresizingMaskIntoConstraints = NO;
    _list = [NSStackView stackViewWithViews:@[]];
    _list.orientation = NSUserInterfaceLayoutOrientationVertical;
    _list.alignment = NSLayoutAttributeLeading;
    _list.spacing = 4;
    _list.edgeInsets = NSEdgeInsetsMake(0, 8, 8, 8);
    _list.translatesAutoresizingMaskIntoConstraints = NO;
    [content addSubview:_list];
    scroll.documentView = content;
    [self addSubview:scroll];

    [NSLayoutConstraint activateConstraints:@[
        [_search.topAnchor constraintEqualToAnchor:self.topAnchor constant:8],
        [_search.leadingAnchor constraintEqualToAnchor:self.leadingAnchor constant:8],
        [_search.trailingAnchor constraintEqualToAnchor:close.leadingAnchor constant:-4],
        [close.trailingAnchor constraintEqualToAnchor:self.trailingAnchor constant:-8],
        [close.centerYAnchor constraintEqualToAnchor:_search.centerYAnchor],
        [scroll.topAnchor constraintEqualToAnchor:_search.bottomAnchor constant:6],
        [scroll.leadingAnchor constraintEqualToAnchor:self.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
        [scroll.bottomAnchor constraintEqualToAnchor:self.bottomAnchor],
        [content.topAnchor constraintEqualToAnchor:scroll.contentView.topAnchor],
        [content.leadingAnchor constraintEqualToAnchor:scroll.contentView.leadingAnchor],
        [content.widthAnchor constraintEqualToAnchor:scroll.contentView.widthAnchor],
        [_list.topAnchor constraintEqualToAnchor:content.topAnchor],
        [_list.leadingAnchor constraintEqualToAnchor:content.leadingAnchor],
        [_list.trailingAnchor constraintEqualToAnchor:content.trailingAnchor],
        [_list.bottomAnchor constraintEqualToAnchor:content.bottomAnchor],
    ]];
    [self fill];
    return self;
}

- (void)focusSearch
{
    _search.stringValue = @"";
    [self fill];
    [self.window makeFirstResponder:_search];
}

- (void)searchChanged:(id)sender
{
    [self fill];
}

- (void)closePanel:(id)sender
{
    if (_onClose) {
        _onClose();
    }
}

- (void)choose:(NSButton*)sender
{
    if (_onChoose) {
        _onChoose(sender.identifier);
    }
}

/// Lists the entries the search finds, under the headings of their sections, three to a row.
- (void)fill
{
    for (NSView* view in [_list.arrangedSubviews copy]) {
        [_list removeArrangedSubview:view];
        [view removeFromSuperview];
    }
    std::string query = _search.stringValue.UTF8String ?: "";
    std::string heading;
    NSStackView* row = nil;
    for (const auto& choice : dd::host::add_choices()) {
        if (!dd::host::add_choice_matches(choice, query)) {
            continue;
        }
        std::string next = dd::host::add_choice_heading(choice);
        if (!row || next != heading) {
            heading = next;
            NSTextField* label = [NSTextField labelWithString:ns(heading)];
            label.font = [NSFont boldSystemFontOfSize:11];
            label.textColor = NSColor.secondaryLabelColor;
            [_list addArrangedSubview:label];
            row = nil;
        }
        if (!row || row.arrangedSubviews.count == kColumns) {
            row = [NSStackView stackViewWithViews:@[]];
            row.orientation = NSUserInterfaceLayoutOrientationHorizontal;
            row.spacing = 2;
            [_list addArrangedSubview:row];
        }
        NSString* value = ns(choice.value);
        NSImage* icon = _icons[value];
        if (!icon) {
            icon = iconImage(choice.value);
            _icons[value] = icon;
        }
        NSButton* button = [NSButton buttonWithTitle:ns(choice.label)
                                               image:icon
                                              target:self
                                              action:@selector(choose:)];
        button.identifier = value;
        dd::mac::set_automation_id(button, dd::host::automation_id::add(choice.value));
        button.imagePosition = NSImageAbove;
        button.bordered = NO;
        button.font = [NSFont systemFontOfSize:10];
        button.lineBreakMode = NSLineBreakByTruncatingTail;
        button.toolTip = ns(choice.label + "\n" + choice.value);
        // Below required, so a few points short (a wide scroller) never breaks the layout.
        NSLayoutConstraint* width = [button.widthAnchor constraintEqualToConstant:kCell];
        width.priority = NSLayoutPriorityRequired - 1;
        width.active = YES;
        [row addArrangedSubview:button];
    }
    if (_list.arrangedSubviews.count == 0) {
        NSTextField* none = [NSTextField labelWithString:@"No kind matches."];
        none.textColor = NSColor.secondaryLabelColor;
        [_list addArrangedSubview:none];
    }
}

@end
