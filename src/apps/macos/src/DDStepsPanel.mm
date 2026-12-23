#import "DDStepsPanel.h"

#import "DDAutomation.h"
#include "host/automation_ids.hpp"

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }
std::string str(NSString* s) { return s.UTF8String ?: ""; }

} // namespace

/// A row's text field: says when it takes the focus, so clicking a row selects it.
@interface DDStepField : NSTextField
@property (nonatomic, copy) void (^onFocus)(void);
@end

@implementation DDStepField
- (BOOL)becomeFirstResponder
{
    BOOL ok = [super becomeFirstResponder];
    if (ok && self.onFocus) {
        self.onFocus();
    }
    return ok;
}
@end

@implementation DDStepsPanel {
    std::vector<dd::editor::StepRow> _rows;
    std::vector<dd::editor::StepTemplate> _templates;
    std::optional<std::size_t> _selected;
    NSPopUpButton* _add;
    NSButton* _up;
    NSButton* _down;
    NSButton* _remove;
    NSStackView* _list;
    NSMutableArray<DDStepField*>* _fields;
    NSTextField* _empty;
    NSTextField* _error;
    BOOL _rebuilding;
}

- (instancetype)initWithFrame:(NSRect)frame
{
    if (!(self = [super initWithFrame:frame])) {
        return nil;
    }
    _fields = [NSMutableArray array];
    NSStackView* stack = [[NSStackView alloc] initWithFrame:NSZeroRect];
    stack.orientation = NSUserInterfaceLayoutOrientationVertical;
    stack.alignment = NSLayoutAttributeLeading;
    stack.spacing = 6;
    stack.edgeInsets = NSEdgeInsetsMake(10, 10, 10, 10);
    stack.translatesAutoresizingMaskIntoConstraints = NO;

    NSTextField* title = [NSTextField labelWithString:@"Steps"];
    title.font = [NSFont boldSystemFontOfSize:12];
    [stack addArrangedSubview:title];

    _add = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:YES];
    _add.toolTip = @"Add a step below the selected one (at the end when none is selected)";
    _add.target = self;
    _add.action = @selector(addChosen:);
    [_add addItemWithTitle:@"Add…"];
    _up = [NSButton buttonWithTitle:@"↑" target:self action:@selector(moveUp:)];
    _up.toolTip = @"Move the selected step up";
    _down = [NSButton buttonWithTitle:@"↓" target:self action:@selector(moveDown:)];
    _down.toolTip = @"Move the selected step down";
    _remove = [NSButton buttonWithTitle:@"Remove" target:self action:@selector(removeRow:)];
    _remove.toolTip = @"Remove the selected step, with the steps inside it";
    dd::mac::set_automation_id(_add, dd::host::automation_id::kStepsAdd);
    dd::mac::set_automation_id(_up, dd::host::automation_id::kStepsUp);
    dd::mac::set_automation_id(_down, dd::host::automation_id::kStepsDown);
    dd::mac::set_automation_id(_remove, dd::host::automation_id::kStepsRemove);
    NSStackView* tools = [NSStackView stackViewWithViews:@[ _add, _up, _down, _remove ]];
    tools.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    tools.spacing = 4;
    [stack addArrangedSubview:tools];

    _list = [[NSStackView alloc] initWithFrame:NSZeroRect];
    _list.orientation = NSUserInterfaceLayoutOrientationVertical;
    _list.alignment = NSLayoutAttributeLeading;
    _list.spacing = 2;
    [stack addArrangedSubview:_list];

    _empty = [NSTextField wrappingLabelWithString:@"No steps yet: add the first one with Add."];
    _empty.textColor = NSColor.secondaryLabelColor;
    _empty.font = [NSFont systemFontOfSize:11];
    [stack addArrangedSubview:_empty];
    _error = [NSTextField wrappingLabelWithString:@""];
    _error.textColor = NSColor.systemRedColor;
    _error.font = [NSFont systemFontOfSize:11];
    _error.hidden = YES;
    [stack addArrangedSubview:_error];
    for (NSView* v in @[ tools, _list, _empty, _error ]) {
        [v.widthAnchor constraintEqualToAnchor:stack.widthAnchor constant:-20].active = YES;
    }

    [self addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.topAnchor constraintEqualToAnchor:self.topAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:self.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
        [stack.bottomAnchor constraintLessThanOrEqualToAnchor:self.bottomAnchor],
    ]];
    self.hidden = YES;
    [self mark];
    return self;
}

- (void)showSteps:(const std::optional<std::vector<dd::editor::StepRow>>&)rows
        templates:(const std::vector<dd::editor::StepTemplate>&)templates
{
    self.hidden = !rows.has_value();
    if (templates != _templates) {
        _templates = templates;
        while (_add.numberOfItems > 1) {
            [_add removeItemAtIndex:1];
        }
        for (std::size_t i = 0; i < _templates.size(); ++i) {
            // Titles may repeat across menus; tags say which template each item is.
            [_add addItemWithTitle:ns(_templates[i].label)];
            _add.lastItem.tag = static_cast<NSInteger>(i);
        }
    }
    std::vector<dd::editor::StepRow> next = rows.value_or(std::vector<dd::editor::StepRow> { });
    if (next == _rows) {
        return;
    }
    _rows = std::move(next);
    if (_selected && *_selected >= _rows.size()) {
        _selected = _rows.empty() ? std::nullopt : std::optional<std::size_t>(_rows.size() - 1);
    }
    [self rebuild];
}

- (void)selectRow:(std::optional<std::size_t>)row
{
    _selected = row && *row < _rows.size() ? row : std::nullopt;
    [self mark];
}

- (std::optional<std::size_t>)selectedRow
{
    return _selected;
}

- (const std::vector<dd::editor::StepRow>&)rows
{
    return _rows;
}

- (std::vector<dd::editor::StepRow>)shownRows
{
    std::vector<dd::editor::StepRow> out = _rows;
    for (NSUInteger i = 0; i < _fields.count && i < out.size(); ++i) {
        out[i].text = str(_fields[i].stringValue);
    }
    return out;
}

- (std::string)error
{
    return _error.hidden ? std::string() : str(_error.stringValue);
}

- (void)run:(dd::editor::StepEdit)edit
        row:(std::optional<std::size_t>)row
       text:(const std::string&)text
{
    std::optional<std::string> problem = self.onEdit ? self.onEdit(edit, row, text) : std::nullopt;
    _error.stringValue = ns(problem.value_or(""));
    _error.hidden = !problem.has_value();
    // An edit that changes nothing (spacing only) leaves the rows as they were: show them so.
    if (!problem) {
        for (NSUInteger i = 0; i < _fields.count && i < _rows.size(); ++i) {
            if (str(_fields[i].stringValue) != _rows[i].text) {
                _fields[i].stringValue = ns(_rows[i].text);
            }
        }
    }
}

- (void)rebuild
{
    // Taking out the row being typed in ends its editing: that is not the person leaving it.
    _rebuilding = YES;
    for (NSView* v in [_list.arrangedSubviews copy]) {
        [_list removeArrangedSubview:v];
        [v removeFromSuperview];
    }
    [_fields removeAllObjects];
    _rebuilding = NO;
    __weak DDStepsPanel* weakSelf = self;
    for (std::size_t i = 0; i < _rows.size(); ++i) {
        const auto& row = _rows[i];
        DDStepField* field = [[DDStepField alloc] initWithFrame:NSZeroRect];
        field.stringValue = ns(row.text);
        field.font = row.kind == dd::editor::StepRow::Kind::Step
            ? [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular]
            : [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightSemibold];
        field.toolTip = [NSString stringWithFormat:@"Step %zu: Return applies the change", i + 1];
        field.tag = static_cast<NSInteger>(i);
        field.target = self;
        field.action = @selector(rowCommitted:);
        field.cell.sendsActionOnEndEditing = YES;
        field.onFocus = ^{
            DDStepsPanel* me = weakSelf;
            if (!me) {
                return;
            }
            me->_selected = i;
            [me mark];
            if (me.onChoose) {
                me.onChoose(me->_selected);
            }
        };
        NSStackView* line = [NSStackView stackViewWithViews:@[ field ]];
        line.edgeInsets = NSEdgeInsetsMake(0, 16.0 * row.depth, 0, 0);
        [_list addArrangedSubview:line];
        [line.widthAnchor constraintEqualToAnchor:_list.widthAnchor].active = YES;
        [_fields addObject:field];
    }
    _empty.hidden = !_rows.empty();
    [self mark];
}

/// Marks the selected row and enables the buttons that work with it.
- (void)mark
{
    for (NSUInteger i = 0; i < _fields.count; ++i) {
        BOOL on = _selected && *_selected == i;
        _fields[i].drawsBackground = YES;
        _fields[i].backgroundColor
            = on ? NSColor.selectedTextBackgroundColor : NSColor.textBackgroundColor;
    }
    const dd::editor::StepRow* row
        = _selected && *_selected < _rows.size() ? &_rows[*_selected] : nullptr;
    _up.enabled = row && row->can_move_up;
    _down.enabled = row && row->can_move_down;
    _remove.enabled = row != nullptr;
}

- (void)rowCommitted:(NSTextField*)field
{
    if (_rebuilding) {
        return;
    }
    auto i = static_cast<std::size_t>(field.tag);
    if (i >= _rows.size() || str(field.stringValue) == _rows[i].text) {
        return;
    }
    // The edit rebuilds the rows, releasing this field: not while it is still sending its action.
    // Dropped when the rows changed meanwhile (a move or a view switch that ended the editing).
    std::string text = str(field.stringValue);
    dd::editor::StepRow was = _rows[i];
    __weak DDStepsPanel* weakSelf = self;
    dispatch_async(dispatch_get_main_queue(), ^{
        DDStepsPanel* me = weakSelf;
        if (!me || i >= me->_rows.size() || me->_rows[i] != was) {
            return;
        }
        [me run:dd::editor::StepEdit::Replace row:i text:text];
    });
}

- (void)addChosen:(NSPopUpButton*)sender
{
    NSInteger tag = sender.selectedItem.tag;
    if (sender.indexOfSelectedItem <= 0 || tag < 0
        || static_cast<std::size_t>(tag) >= _templates.size()) {
        return;
    }
    [self run:dd::editor::StepEdit::Insert
          row:_selected
         text:_templates[static_cast<std::size_t>(tag)].text];
}

- (void)moveUp:(id)sender
{
    if (_selected) {
        [self run:dd::editor::StepEdit::MoveUp row:_selected text:""];
    }
}

- (void)moveDown:(id)sender
{
    if (_selected) {
        [self run:dd::editor::StepEdit::MoveDown row:_selected text:""];
    }
}

- (void)removeRow:(id)sender
{
    if (_selected) {
        [self run:dd::editor::StepEdit::Remove row:_selected text:""];
    }
}

- (BOOL)addTemplate:(NSString*)label
{
    if (self.hidden) {
        return NO;
    }
    for (std::size_t i = 0; i < _templates.size(); ++i) {
        if (ns(_templates[i].label) != nil && [ns(_templates[i].label) isEqualToString:label]) {
            [self run:dd::editor::StepEdit::Insert row:_selected text:_templates[i].text];
            return YES;
        }
    }
    return NO;
}

- (BOOL)typeRow:(std::size_t)row text:(NSString*)text
{
    if (self.hidden || row >= _fields.count) {
        return NO;
    }
    _selected = row;
    [self mark];
    _fields[row].stringValue = text;
    // As Return does, at once: a script reads the result on its next line.
    if (str(text) != _rows[row].text) {
        [self run:dd::editor::StepEdit::Replace row:row text:str(text)];
    }
    return YES;
}

- (BOOL)press:(NSString*)button
{
    NSButton* b = [button isEqualToString:@"up"] ? _up
        : [button isEqualToString:@"down"]       ? _down
        : [button isEqualToString:@"remove"]     ? _remove
                                                 : nil;
    if (self.hidden || !b || !b.enabled) {
        return NO;
    }
    [b performClick:nil];
    return YES;
}

@end
