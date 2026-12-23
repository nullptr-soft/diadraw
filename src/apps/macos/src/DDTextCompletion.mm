#import "DDTextCompletion.h"

#include <algorithm>
#include <optional>
#include <string>

#include "diadraw/base/text.hpp"

namespace {

constexpr CGFloat kWidth = 320;
constexpr CGFloat kRowHeight = 20;
constexpr NSInteger kRowsShown = 10;
/// Rows a Page Up or Page Down moves by.
constexpr std::size_t kPage = 8;

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

/// The label with what the typed word matched in bold, and the detail after it, dimmed.
NSAttributedString* row_text(const dd::complete::Item& item)
{
    NSFont* font = [NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightRegular];
    NSFont* bold = [NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightBold];
    NSMutableAttributedString* out = [[NSMutableAttributedString alloc] init];
    auto append = [&](const std::string& text, NSFont* f, NSColor* colour) {
        [out appendAttributedString:[[NSAttributedString alloc]
                                        initWithString:ns(text)
                                            attributes:@ {
                                                NSFontAttributeName : f,
                                                NSForegroundColorAttributeName : colour
                                            }]];
    };
    for (const auto& run : dd::complete::label_runs(item)) {
        append(std::string(run.text), run.matched ? bold : font, NSColor.labelColor);
    }
    if (!item.detail.empty()) {
        append("   " + item.detail, font, NSColor.secondaryLabelColor);
    }
    return out;
}

} // namespace

@implementation DDTextCompletion {
    NSTextView* __weak _view;
    std::optional<dd::complete::Completer> _completer;
    NSPanel* _panel;
    NSTableView* _table;
    /// What the change being made typed, from willReplaceRange:with: to textChanged:, and the
    /// character before it ('\0' at the start, 0x80 for one outside ASCII).
    std::optional<std::string> _typed;
    char _before;
    /// Set while an accepted item is written, which the list must not take for typing.
    BOOL _accepting;
}

- (instancetype)initWithTextView:(NSTextView*)view source:(dd::complete::Completer::Source)source
{
    if (!(self = [super init])) {
        return nil;
    }
    _view = view;
    _completer.emplace(std::move(source));

    _table = [[NSTableView alloc] initWithFrame:NSZeroRect];
    NSTableColumn* column = [[NSTableColumn alloc] initWithIdentifier:@"item"];
    column.width = kWidth;
    [_table addTableColumn:column];
    _table.headerView = nil;
    _table.rowHeight = kRowHeight;
    _table.dataSource = self;
    _table.delegate = self;
    _table.target = self;
    _table.action = @selector(rowClicked:);
    _table.refusesFirstResponder = YES; // the text keeps the focus, so typing filters the list
    NSScrollView* scroll =
        [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, kWidth, kRowHeight)];
    scroll.documentView = _table;
    scroll.hasVerticalScroller = YES;
    scroll.borderType = NSNoBorder;
    scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

    _panel = [[NSPanel alloc]
        initWithContentRect:NSMakeRect(0, 0, kWidth, kRowHeight)
                  styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                    backing:NSBackingStoreBuffered
                      defer:YES];
    _panel.becomesKeyOnlyIfNeeded = YES;
    _panel.hasShadow = YES;
    _panel.releasedWhenClosed = NO;
    _panel.contentView = scroll;

    [NSNotificationCenter.defaultCenter addObserver:self
                                           selector:@selector(windowResignedKey:)
                                               name:NSWindowDidResignKeyNotification
                                             object:nil];
    return self;
}

- (void)dealloc
{
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [_panel.parentWindow removeChildWindow:_panel];
    [_panel orderOut:nil];
}

// ── What the text view tells ──

- (std::string)text
{
    return _view.string.UTF8String ?: "";
}

- (std::size_t)caretIn:(const std::string&)text
{
    return dd::byte_offset(text, _view.selectedRange.location);
}

- (void)willReplaceRange:(NSRange)range with:(NSString*)string
{
    if (_accepting || !string) {
        return;
    }
    _typed = std::string(string.UTF8String ?: "");
    NSString* text = _view.string;
    const bool inside = range.location > 0 && range.location <= text.length;
    const unichar before = inside ? [text characterAtIndex:range.location - 1] : 0;
    _before = before < 0x80 ? static_cast<char>(before) : static_cast<char>(0x80);
}

- (void)textChanged:(BOOL)appEdit
{
    std::optional<std::string> typed = std::move(_typed);
    _typed.reset();
    if (_accepting) {
        return;
    }
    // A change nothing announced (an undo, a script) or the app's own closes the list.
    if (appEdit || !typed) {
        return [self close];
    }
    // Most keys neither open nor filter a list: the whole text is read only for those that do.
    if (typed->empty() ? !_completer->is_open() : !_completer->wants(*typed, _before)) {
        return;
    }
    const std::string text = [self text];
    _completer->text_changed(text, *typed, [self caretIn:text]);
    [self show];
}

- (void)selectionDidChange
{
    if (_typed || _accepting || !_completer->is_open()) {
        return;
    }
    _completer->caret_moved([self caretIn:[self text]]);
    if (!_completer->is_open()) {
        [self show];
    }
}

- (BOOL)doCommandBySelector:(SEL)selector
{
    using Key = dd::complete::Completer::Key;
    if (selector == @selector(complete:)) { // ⌥Esc, rather than the text view's own list
        const std::string text = [self text];
        _completer->invoke(text, [self caretIn:text]);
        [self show];
        return YES;
    }
    // Esc with the list closed: NSTextView would open its own word list, or beep with none.
    if (!_completer->is_open()) {
        return selector == @selector(cancelOperation:);
    }
    if (selector == @selector(moveUp:)) {
        _completer->key(Key::Up);
    } else if (selector == @selector(moveDown:)) {
        _completer->key(Key::Down);
    } else if (selector == @selector(pageUp:) || selector == @selector(scrollPageUp:)) {
        _completer->key(Key::PageUp, kPage);
    } else if (selector == @selector(pageDown:) || selector == @selector(scrollPageDown:)) {
        _completer->key(Key::PageDown, kPage);
    } else if (selector == @selector(cancelOperation:)) {
        _completer->key(Key::Close);
    } else if (selector == @selector(insertNewline:) || selector == @selector(insertTab:)) {
        [self accept:std::nullopt];
        return YES;
    } else {
        return NO;
    }
    if (_completer->is_open()) {
        [self selectRow];
    } else {
        [self show];
    }
    return YES;
}

- (void)windowResignedKey:(NSNotification*)note
{
    if (note.object == _view.window) {
        [self close];
    }
}

- (void)rowClicked:(id)sender
{
    NSInteger row = _table.clickedRow;
    if (row >= 0) {
        [self accept:static_cast<std::size_t>(row)];
    }
    [_view.window makeKeyWindow];
    [_view.window makeFirstResponder:_view];
}

// ── The list ──

- (void)close
{
    _completer->close();
    [self show];
}

- (void)accept:(std::optional<std::size_t>)index
{
    auto accepted = index ? _completer->accept(*index) : _completer->accept();
    [self show];
    NSTextView* view = _view;
    if (!accepted || !view) {
        return;
    }
    const std::string before = [self text];
    const NSUInteger from = dd::utf16_offset(before, accepted->edit.from);
    const NSUInteger to = dd::utf16_offset(before, accepted->edit.to);
    NSRange range = NSMakeRange(from, to - from);
    NSString* insert = ns(accepted->edit.insert);
    _accepting = YES;
    [view breakUndoCoalescing];
    if ([view shouldChangeTextInRange:range replacementString:insert]) {
        [view.textStorage replaceCharactersInRange:range withString:insert];
        [view didChangeText];
    }
    const std::string after = [self text];
    const NSUInteger select_from = dd::utf16_offset(after, accepted->select_from);
    const NSUInteger select_to = dd::utf16_offset(after, accepted->select_to);
    view.selectedRange = NSMakeRange(select_from, select_to - select_from);
    [view breakUndoCoalescing];
    _accepting = NO;
    [view scrollRangeToVisible:view.selectedRange];
}

/// Shows the completer's items under the word being completed, or hides the panel when it closed.
- (void)show
{
    NSTextView* view = _view;
    if (!_completer->is_open() || !view.window) {
        [_panel.parentWindow removeChildWindow:_panel];
        [_panel orderOut:nil];
        return;
    }
    [_table reloadData];
    const std::string text = [self text];
    const NSUInteger from = dd::utf16_offset(text, _completer->replaced().from);
    NSRect word = [view firstRectForCharacterRange:NSMakeRange(from, 0) actualRange:nullptr];
    const NSInteger rows
        = std::min<NSInteger>(static_cast<NSInteger>(_completer->items().size()), kRowsShown);
    const CGFloat height = rows * (kRowHeight + _table.intercellSpacing.height) + 2;
    [_panel setFrame:NSMakeRect(NSMinX(word), NSMinY(word) - height - 2, kWidth, height)
             display:YES];
    if (_panel.parentWindow != view.window) {
        [_panel.parentWindow removeChildWindow:_panel];
        [view.window addChildWindow:_panel ordered:NSWindowAbove];
    }
    [_panel orderFront:nil];
    [self selectRow];
}

- (void)selectRow
{
    const auto row = static_cast<NSInteger>(_completer->selected());
    [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:static_cast<NSUInteger>(row)]
        byExtendingSelection:NO];
    [_table scrollRowToVisible:row];
}

- (dd::canvas::CompletionList)list
{
    return dd::canvas::completion_list(*_completer);
}

// ── NSTableViewDataSource ──

- (NSInteger)numberOfRowsInTableView:(NSTableView*)table
{
    return _completer->is_open() ? static_cast<NSInteger>(_completer->items().size()) : 0;
}

- (id)tableView:(NSTableView*)table
    objectValueForTableColumn:(NSTableColumn*)column
                          row:(NSInteger)row
{
    const auto& items = _completer->items();
    if (row < 0 || static_cast<std::size_t>(row) >= items.size()) {
        return @"";
    }
    return row_text(items[static_cast<std::size_t>(row)]);
}

@end
