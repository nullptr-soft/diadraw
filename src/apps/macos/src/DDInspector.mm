#import "DDInspector.h"

#import "DDAutomation.h"

#import "DDPropertiesTable.h"
#import "DDStyleEditor.h"

#include <algorithm>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "host/automation_ids.hpp"
#include "host/field_editors.hpp"

using dd::host::ElementFields;
using dd::host::RelationshipFields;

@interface DDInspector () <NSTextFieldDelegate, NSComboBoxDelegate, NSTokenFieldDelegate>
- (void)commit:(id)sender;
@end

/// A pop-up of fixed values (an end's facts), each shown by its own title.
@interface DDChoicePopUp : NSPopUpButton
/// What each item stands for, in the order of the items.
@property (nonatomic, copy) NSArray<NSString*>* values;
@end

@implementation DDChoicePopUp
@end

/// A predefined style's swatch: its fill, framed in its line colour, ringed when the item has it.
@interface DDSwatchButton : NSButton
@property (nonatomic, copy) NSString* lookTag;
@property (nonatomic, strong) NSColor* fill;
@property (nonatomic, strong) NSColor* stroke;
@property (nonatomic) BOOL on;
@end

@implementation DDSwatchButton
- (NSSize)intrinsicContentSize
{
    return NSMakeSize(34, 22);
}
- (void)drawRect:(NSRect)dirty
{
    NSRect box = NSInsetRect(self.bounds, 3, 3);
    NSBezierPath* path = [NSBezierPath bezierPathWithRoundedRect:box xRadius:3 yRadius:3];
    if (self.fill) {
        [self.fill setFill];
        [path fill];
    }
    if (self.stroke) {
        [self.stroke setStroke];
        path.lineWidth = 1.5;
        [path stroke];
    }
    if (self.on) {
        NSBezierPath* ring =
            [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds, 0.75, 0.75)
                                            xRadius:5
                                            yRadius:5];
        [NSColor.labelColor setStroke];
        ring.lineWidth = 1.5;
        [ring stroke];
    }
}
@end

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }
std::string str(NSString* s) { return s.UTF8String ?: ""; }

/// How a field is edited.
enum class Control {
    Text,
    Multiline,
    Choice, ///< a pop-up of the field's `choices` (an end's facts)
    Kind, ///< a combo box of the kinds
    Shape, ///< a combo box of the shapes
    Multiplicity, ///< a combo box of the multiplicities the shown line's kind offers
    Classifiers, ///< a token field, as Tags, completing the classifiers the document uses
    Tags, ///< a token field
    Style, ///< a DDStyleEditor
    Props, ///< a DDPropertiesTable
    Area, ///< a DDTextArea: Return starts a new line
};

template <class Fields> struct Field {
    NSString* key;
    NSString* label;
    NSString* placeholder;
    std::string Fields::* member;
    Control control = Control::Text;
    /// For Control::Choice: the values and what the pop-up shows for them.
    const std::vector<dd::host::Choice>* choices = nullptr;
};

const std::vector<Field<ElementFields>>& element_fields()
{
    static const std::vector<Field<ElementFields>> all {
        { @"id", @"Id", @"", &ElementFields::local_id },
        { @"kind", @"Kind", @"container", &ElementFields::kind, Control::Kind },
        { @"name", @"Name", @"", &ElementFields::name },
        { @"classifiers", @"Classifiers", @"", &ElementFields::classifiers, Control::Classifiers },
        { @"shape", @"Shape", @"from the kind", &ElementFields::shape, Control::Shape },
        { @"tags", @"Tags", @"external, legacy", &ElementFields::tags, Control::Tags },
        { @"description", @"Description", @"", &ElementFields::description, Control::Area },
        { @"compartments", @"Compartments (one line each, its word first)", @"attribute + id: Int",
            &ElementFields::compartments, Control::Area },
        { @"on", @"Attached to", @"none (an element id or a line name)", &ElementFields::on },
        { @"in", @"In groups", @"none (element ids, comma-separated)", &ElementFields::in },
        { @"facts", @"Facts (one per line: name value)", @"", &ElementFields::facts,
            Control::Area },
        { @"style", @"Style", @"", &ElementFields::style, Control::Style },
        { @"props", @"Properties", @"", &ElementFields::props, Control::Props },
        { @"shared-styles", @"Shared styles", @"container: fill=#438dd5 (one block per line)",
            &ElementFields::shared_styles, Control::Multiline },
    };
    return all;
}

const std::vector<Field<RelationshipFields>>& relationship_fields()
{
    static const std::vector<Field<RelationshipFields>> all {
        { @"label", @"Label", @"", &RelationshipFields::label },
        { @"source-role", @"Source role", @"none", &RelationshipFields::source_role },
        { @"source-multiplicity", @"Source multiplicity", @"none",
            &RelationshipFields::source_multiplicity, Control::Multiplicity },
        { @"source-navigable", @"Source navigable", @"", &RelationshipFields::source_navigable,
            Control::Choice, &dd::host::navigable_choices() },
        { @"source-aggregation", @"Source aggregation", @"",
            &RelationshipFields::source_aggregation, Control::Choice,
            &dd::host::aggregation_choices() },
        { @"source-owned", @"Source owned", @"", &RelationshipFields::source_owned, Control::Choice,
            &dd::host::owned_choices() },
        { @"source-qualifiers", @"Source qualifiers (one per line)", @"id: UUID",
            &RelationshipFields::source_qualifiers, Control::Area },
        { @"target-role", @"Target role", @"none", &RelationshipFields::target_role },
        { @"target-multiplicity", @"Target multiplicity", @"none",
            &RelationshipFields::target_multiplicity, Control::Multiplicity },
        { @"target-navigable", @"Target navigable", @"", &RelationshipFields::target_navigable,
            Control::Choice, &dd::host::navigable_choices() },
        { @"target-aggregation", @"Target aggregation", @"",
            &RelationshipFields::target_aggregation, Control::Choice,
            &dd::host::aggregation_choices() },
        { @"target-owned", @"Target owned", @"", &RelationshipFields::target_owned, Control::Choice,
            &dd::host::owned_choices() },
        { @"target-qualifiers", @"Target qualifiers (one per line)", @"id: UUID",
            &RelationshipFields::target_qualifiers, Control::Area },
        { @"in", @"In groups", @"none (element ids, comma-separated)", &RelationshipFields::in },
        { @"classifiers", @"Classifiers", @"", &RelationshipFields::classifiers,
            Control::Classifiers },
        { @"kind", @"Kind", @"none", &RelationshipFields::kind, Control::Kind },
        { @"name", @"Name (optional id)", @"derived from the ends", &RelationshipFields::name },
        { @"tags", @"Tags", @"async, legacy", &RelationshipFields::tags, Control::Tags },
        { @"style", @"Style", @"", &RelationshipFields::style, Control::Style },
        { @"props", @"Properties", @"", &RelationshipFields::props, Control::Props },
        { @"facts", @"Facts (one per line: name value)", @"", &RelationshipFields::facts,
            Control::Area },
    };
    return all;
}

NSStackView* make_stack()
{
    NSStackView* stack = [[NSStackView alloc] initWithFrame:NSZeroRect];
    stack.orientation = NSUserInterfaceLayoutOrientationVertical;
    stack.alignment = NSLayoutAttributeLeading;
    stack.spacing = 4;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    return stack;
}

NSString* valueOf(NSView* view)
{
    if ([view isKindOfClass:DDStyleEditor.class]) {
        return ((DDStyleEditor*)view).style;
    }
    if ([view isKindOfClass:DDPropertiesTable.class]) {
        return ((DDPropertiesTable*)view).text;
    }
    if ([view isKindOfClass:DDTextArea.class]) {
        return ((DDTextArea*)view).text;
    }
    if ([view isKindOfClass:DDChoicePopUp.class]) {
        DDChoicePopUp* popup = (DDChoicePopUp*)view;
        NSInteger at = popup.indexOfSelectedItem;
        return at >= 0 && at < (NSInteger)popup.values.count ? popup.values[at] : @"";
    }
    if ([view isKindOfClass:NSTokenField.class]) {
        std::vector<std::string> tags;
        id value = ((NSTokenField*)view).objectValue;
        if ([value isKindOfClass:NSArray.class]) {
            for (id token in (NSArray*)value) {
                if ([token isKindOfClass:NSString.class]) {
                    for (auto& tag : dd::host::split_tags(str(token))) {
                        tags.push_back(tag); // `a, b` typed as one
                    }
                }
            }
        } else if ([value isKindOfClass:NSString.class]) {
            tags = dd::host::split_tags(str(value));
        }
        return ns(dd::host::join_tags(tags));
    }
    return ((NSControl*)view).stringValue;
}

void setValue(NSView* view, NSString* value, bool keepTyping)
{
    if ([view isKindOfClass:DDStyleEditor.class]) {
        [(DDStyleEditor*)view showStyle:value keepTyping:keepTyping];
    } else if ([view isKindOfClass:DDPropertiesTable.class]) {
        [(DDPropertiesTable*)view showText:value keepTyping:keepTyping];
    } else if ([view isKindOfClass:DDTextArea.class]) {
        ((DDTextArea*)view).text = value;
    } else if ([view isKindOfClass:DDChoicePopUp.class]) {
        NSUInteger at = [((DDChoicePopUp*)view).values indexOfObject:value];
        [(DDChoicePopUp*)view selectItemAtIndex:at == NSNotFound ? -1 : (NSInteger)at];
    } else if ([view isKindOfClass:NSTokenField.class]) {
        NSMutableArray<NSString*>* tokens = [NSMutableArray array];
        for (const auto& tag : dd::host::split_tags(str(value))) {
            [tokens addObject:ns(tag)];
        }
        ((NSTokenField*)view).objectValue = tokens;
    } else {
        ((NSControl*)view).stringValue = value;
    }
}

/// True while `view` (or, for the style editor, one of its fields) is being typed in.
bool typing(NSView* view)
{
    if ([view isKindOfClass:DDStyleEditor.class]) {
        return ((DDStyleEditor*)view).editing;
    }
    if ([view isKindOfClass:DDPropertiesTable.class]) {
        return ((DDPropertiesTable*)view).editing;
    }
    if ([view isKindOfClass:DDTextArea.class]) {
        return ((DDTextArea*)view).editing;
    }
    NSControl* control = (NSControl*)view;
    // A field editor is first responder while a field is being typed in.
    return control.currentEditor && view.window.firstResponder == control.currentEditor;
}

NSTextField* small_label(NSString* text)
{
    NSTextField* label = [NSTextField labelWithString:text];
    label.font = [NSFont systemFontOfSize:11];
    label.textColor = NSColor.secondaryLabelColor;
    return label;
}

/// Adds a label and a control per field to `stack`.
template <class Fields>
void build(DDInspector* owner, NSStackView* stack, const std::vector<Field<Fields>>& fields,
    dd::StyleTarget target, NSMutableArray<NSView*>* inputs)
{
    for (const auto& f : fields) {
        NSView* control;
        switch (f.control) {
        case Control::Choice: {
            DDChoicePopUp* popup = [[DDChoicePopUp alloc] initWithFrame:NSZeroRect pullsDown:NO];
            NSCAssert(f.choices, @"a Choice field lists its choices");
            NSMutableArray<NSString*>* values = [NSMutableArray array];
            // Without its list (a release build, where the assertion is gone) the pop-up is empty,
            // and setField:to: refuses every value for it.
            if (f.choices) {
                for (const auto& c : *f.choices) {
                    [values addObject:ns(c.value)];
                    // Through the menu, which keeps an item whose title another has (the pop-up's
                    // own addItemWithTitle: would drop the earlier one and put `values` out of
                    // step).
                    [popup.menu addItemWithTitle:ns(c.label) action:nil keyEquivalent:@""];
                }
            }
            popup.values = values;
            popup.font = [NSFont systemFontOfSize:12];
            popup.target = owner;
            popup.action = @selector(commit:); // picking an entry applies it at once
            control = popup;
            break;
        }
        case Control::Kind:
        case Control::Shape:
        case Control::Multiplicity: {
            // A list to pick from that still takes a new value typed in.
            NSComboBox* combo = [[NSComboBox alloc] initWithFrame:NSZeroRect];
            combo.completes = YES;
            combo.numberOfVisibleItems = 16;
            combo.placeholderString = f.placeholder;
            combo.font = [NSFont systemFontOfSize:12];
            combo.delegate = owner;
            combo.target = owner;
            combo.action = @selector(commit:);
            control = combo;
            break;
        }
        case Control::Classifiers:
        case Control::Tags: {
            NSTokenField* tokens = [[NSTokenField alloc] initWithFrame:NSZeroRect];
            tokens.tokenizingCharacterSet =
                [NSCharacterSet characterSetWithCharactersInString:@","];
            tokens.placeholderString = f.placeholder;
            tokens.font = [NSFont systemFontOfSize:12];
            tokens.delegate = owner;
            tokens.target = owner;
            tokens.action = @selector(commit:);
            control = tokens;
            break;
        }
        case Control::Style: {
            DDStyleEditor* editor = [[DDStyleEditor alloc] initWithTarget:target];
            __weak DDInspector* weakOwner = owner;
            __weak DDStyleEditor* weakEditor = editor;
            editor.onChange = ^{ [weakOwner commit:weakEditor]; };
            control = editor;
            break;
        }
        case Control::Props: {
            DDPropertiesTable* table = [[DDPropertiesTable alloc] initWithFrame:NSZeroRect];
            __weak DDInspector* weakOwner = owner;
            __weak DDPropertiesTable* weakTable = table;
            table.onChange = ^{ [weakOwner commit:weakTable]; };
            control = table;
            break;
        }
        case Control::Area: {
            DDTextArea* area = [[DDTextArea alloc] initWithFrame:NSZeroRect];
            __weak DDInspector* weakOwner = owner;
            __weak DDTextArea* weakArea = area;
            area.onCommit = ^{ [weakOwner commit:weakArea]; };
            control = area;
            break;
        }
        case Control::Text:
        case Control::Multiline: {
            NSTextField* input = [NSTextField textFieldWithString:@""];
            input.placeholderString = f.placeholder;
            input.font = [NSFont systemFontOfSize:12];
            input.delegate = owner;
            input.target = owner;
            input.action = @selector(commit:);
            if (f.control == Control::Multiline) {
                input.usesSingleLineMode = NO;
                input.cell.wraps = YES;
                input.cell.scrollable = NO;
                [input.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
            }
            control = input;
            break;
        }
        }
        control.identifier = f.key;
        // The id the end-to-end tests find the field by: on the text view typed into for a text
        // area, as in the other apps, and on a composite field (the style editor, the properties
        // table) as a group named like the field.
        std::string automation_id = std::is_same_v<Fields, ElementFields>
            ? dd::host::automation_id::element(f.key.UTF8String)
            : dd::host::automation_id::relationship(f.key.UTF8String);
        if ([control isKindOfClass:DDTextArea.class]) {
            dd::mac::set_automation_id(((DDTextArea*)control).textView, automation_id);
        } else if (f.control == Control::Style || f.control == Control::Props) {
            dd::mac::set_group_automation_id(control, automation_id, f.label);
        } else {
            dd::mac::set_automation_id(control, automation_id);
        }
        NSTextField* label = small_label(f.label);
        if (f.control == Control::Style) {
            label.font = [NSFont boldSystemFontOfSize:11];
            label.textColor = NSColor.labelColor;
            [stack setCustomSpacing:12 afterView:stack.arrangedSubviews.lastObject];
        }
        [stack addArrangedSubview:label];
        [stack addArrangedSubview:control];
        [stack setCustomSpacing:f.control == Control::Style ? 12 : 8 afterView:control];
        [control.widthAnchor constraintEqualToAnchor:stack.widthAnchor].active = YES;
        [inputs addObject:control];
        if ([f.key isEqualToString:@"facts"]) {
            // What the item's kind declares, under the field (show_hint fills it); not an input.
            NSTextField* hint = small_label(@"");
            hint.identifier = @"facts-hint";
            hint.lineBreakMode = NSLineBreakByWordWrapping;
            hint.maximumNumberOfLines = 0;
            hint.hidden = YES;
            [stack setCustomSpacing:2 afterView:control];
            [stack addArrangedSubview:hint];
            [stack setCustomSpacing:8 afterView:hint];
            [hint.widthAnchor constraintEqualToAnchor:stack.widthAnchor].active = YES;
            // Under an element's: a pop-up for each fact that names an element (showFactPickers:
            // fills it); not an input.
            if constexpr (!std::is_same_v<Fields, ElementFields>) {
                continue;
            }
            NSStackView* pickers = [NSStackView stackViewWithViews:@[]];
            pickers.identifier = @"fact-pickers";
            pickers.orientation = NSUserInterfaceLayoutOrientationVertical;
            pickers.alignment = NSLayoutAttributeLeading;
            pickers.spacing = 4;
            pickers.hidden = YES;
            [stack addArrangedSubview:pickers];
            [stack setCustomSpacing:8 afterView:pickers];
            [pickers.widthAnchor constraintEqualToAnchor:stack.widthAnchor].active = YES;
        }
    }
}

/// Shows `text` under a panel's Facts field, or hides it when there is none.
void show_hint(NSStackView* stack, const std::string& text)
{
    for (NSView* view in stack.arrangedSubviews) {
        if ([view.identifier isEqualToString:@"facts-hint"]) {
            ((NSTextField*)view).stringValue = ns(text);
            view.hidden = text.empty();
        }
    }
}

/// Fills a panel's controls; a field being typed in keeps its text when the item is the same.
template <class Fields>
void fill(const std::vector<Field<Fields>>& fields, NSArray<NSView*>* inputs, const Fields& shown,
    bool same)
{
    for (std::size_t i = 0; i < fields.size(); ++i) {
        NSView* input = inputs[i];
        if ([input isKindOfClass:DDStyleEditor.class]) {
            if (!same) {
                [(DDStyleEditor*)input endColorEditing];
            }
            setValue(input, ns(shown.*(fields[i].member)), same);
            continue;
        }
        if (same && typing(input)) {
            continue;
        }
        setValue(input, ns(shown.*(fields[i].member)), same);
    }
}

/// The panel's fields as typed, and whether any differs from what is shown.
template <class Fields>
bool typed(const std::vector<Field<Fields>>& fields, NSArray<NSView*>* inputs, const Fields& shown,
    Fields& out)
{
    out = shown;
    bool changed = false;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        out.*(fields[i].member) = str(valueOf(inputs[i]));
        changed = changed || out.*(fields[i].member) != shown.*(fields[i].member);
    }
    return changed;
}

/// Outlines a field red with why as its tooltip, or takes that off (`problem` null).
void mark(NSView* view, const std::string* problem)
{
    if (!problem) {
        if (!view.layer || view.layer.borderWidth == 0) {
            return;
        }
        view.layer.borderWidth = 0;
        view.toolTip = nil;
        return;
    }
    view.wantsLayer = YES;
    view.layer.borderColor = NSColor.systemRedColor.CGColor;
    view.layer.borderWidth = 2;
    view.layer.cornerRadius = 4;
    view.toolTip = ns(*problem);
}

/// Outlines the fields the edit as typed would refuse; returns them.
template <class Fields, class Check>
std::vector<dd::editor::FieldProblem> check(const std::vector<Field<Fields>>& fields,
    NSArray<NSView*>* inputs, const std::optional<Fields>& shown, Check with)
{
    std::vector<dd::editor::FieldProblem> problems, out;
    if (shown && with) {
        Fields edited;
        typed(fields, inputs, *shown, edited);
        problems = with(edited);
    }
    for (std::size_t i = 0; i < fields.size(); ++i) {
        std::string key = str(fields[i].key);
        auto it = std::ranges::find(problems, key, &dd::editor::FieldProblem::field);
        mark(inputs[i], it == problems.end() ? nullptr : &it->message);
        if (it != problems.end()) {
            out.push_back(*it);
        }
    }
    return out;
}

void set_items(NSComboBox* combo, const std::vector<dd::host::Choice>& choices)
{
    [combo removeAllItems];
    NSMutableArray<NSString*>* values = [NSMutableArray array];
    for (const auto& c : choices) {
        [values addObject:ns(c.value)];
    }
    [combo addItemsWithObjectValues:values];
}

} // namespace

@implementation DDInspector {
    NSTextField* _title;
    /// The predefined styles' swatches, in rows, and what they show.
    NSStackView* _swatchRows;
    std::vector<dd::editor::StyleSwatch> _swatches;
    NSStackView* _elementStack;
    NSStackView* _relationshipStack;
    /// One control per field, in the order of element_fields() and relationship_fields().
    NSMutableArray<NSView*>* _elementInputs;
    NSMutableArray<NSView*>* _relationshipInputs;
    std::optional<ElementFields> _element;
    std::optional<RelationshipFields> _relationship;
    dd::host::FieldChoices _choices;
    BOOL _filling;
    std::vector<dd::editor::FieldProblem> _invalid;
    /// The pickers under the element's Facts field, as last built.
    std::vector<dd::host::FactPicker> _pickersShown;
    /// While a pick commits: the pop-up that picked is still sending its action, so pop-ups whose
    /// entries changed are rebuilt once it returns, from the last pickers asked for
    /// (_pendingPickers).
    BOOL _picking;
    std::optional<std::pair<std::vector<dd::host::FactPicker>, std::string>> _pendingPickers;
}

- (instancetype)initWithFrame:(NSRect)frame
{
    if (!(self = [super initWithFrame:frame])) {
        return nil;
    }
    _elementInputs = [NSMutableArray array];
    _relationshipInputs = [NSMutableArray array];
    NSStackView* stack = make_stack();
    stack.edgeInsets = NSEdgeInsetsMake(10, 10, 10, 10);

    _title = [NSTextField labelWithString:@""];
    _title.font = [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular];
    _title.textColor = NSColor.secondaryLabelColor;
    _title.lineBreakMode = NSLineBreakByTruncatingMiddle;
    [stack addArrangedSubview:_title];
    [stack setCustomSpacing:8 afterView:_title];

    _swatchRows = make_stack();
    _swatchRows.spacing = 2;
    _swatchRows.hidden = YES;
    _swatchRows.accessibilityLabel = @"Styles";
    [stack addArrangedSubview:_swatchRows];
    [stack setCustomSpacing:10 afterView:_swatchRows];

    // One stack of fields per kind of item; only the one for the selection is shown.
    _elementStack = make_stack();
    _relationshipStack = make_stack();
    for (NSStackView* panel in @[ _elementStack, _relationshipStack ]) {
        [stack addArrangedSubview:panel];
        [panel.widthAnchor constraintEqualToAnchor:stack.widthAnchor constant:-20].active = YES;
        panel.hidden = YES;
    }
    build(self, _elementStack, element_fields(), dd::StyleTarget::Elements, _elementInputs);
    build(self, _relationshipStack, relationship_fields(), dd::StyleTarget::Relationships,
        _relationshipInputs);

    [self addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.topAnchor constraintEqualToAnchor:self.topAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:self.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
        [stack.bottomAnchor constraintLessThanOrEqualToAnchor:self.bottomAnchor],
    ]];
    self.hidden = YES;
    return self;
}

- (void)showSwatches:(const std::vector<dd::editor::StyleSwatch>&)swatches
{
    if (swatches == _swatches) {
        return;
    }
    _swatches = swatches;
    for (NSView* row in [_swatchRows.arrangedSubviews copy]) {
        [row removeFromSuperview];
    }
    constexpr std::size_t kPerRow = 5;
    NSStackView* row = nil;
    for (std::size_t i = 0; i < _swatches.size(); ++i) {
        const auto& swatch = _swatches[i];
        if (i % kPerRow == 0) {
            row = [NSStackView stackViewWithViews:@[]];
            row.orientation = NSUserInterfaceLayoutOrientationHorizontal;
            row.spacing = 4;
            [_swatchRows addArrangedSubview:row];
        }
        DDSwatchButton* button = [[DDSwatchButton alloc] initWithFrame:NSMakeRect(0, 0, 34, 22)];
        button.bordered = NO;
        button.title = @"";
        button.lookTag = ns(swatch.tag);
        button.fill = dd::mac::color_of(swatch.fill);
        button.stroke = dd::mac::color_of(swatch.stroke);
        button.on = swatch.on;
        button.toolTip = swatch.on
            ? [NSString stringWithFormat:@"Remove tag \"%@\"", button.lookTag]
            : [NSString stringWithFormat:@"Tag \"%@\"", button.lookTag];
        button.accessibilityLabel = button.lookTag;
        dd::mac::set_automation_id(button, dd::host::automation_id::look(swatch.tag));
        button.target = self;
        button.action = @selector(swatchClicked:);
        [row addArrangedSubview:button];
    }
    _swatchRows.hidden = _swatches.empty();
}

- (void)swatchClicked:(DDSwatchButton*)sender
{
    // Once the click has returned: the change shows the swatches again, which removes the button.
    NSString* tag = sender.lookTag;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (self.onStyleTag) {
            self.onStyleTag(str(tag));
        }
    });
}

- (BOOL)clickSwatch:(NSString*)tag
{
    if (self.hidden
        || std::ranges::find(_swatches, str(tag), &dd::editor::StyleSwatch::tag)
            == _swatches.end()) {
        return NO;
    }
    if (self.onStyleTag) {
        self.onStyleTag(str(tag));
    }
    return YES;
}

- (void)setChoices:(const dd::host::FieldChoices&)choices
{
    bool kinds = choices.kinds != _choices.kinds;
    bool shapes = choices.shapes != _choices.shapes;
    bool line_kinds = choices.relationship_kinds != _choices.relationship_kinds;
    _choices = choices;
    for (NSArray<NSView*>* inputs in @[ _elementInputs, _relationshipInputs ]) {
        bool relationship = inputs == _relationshipInputs;
        for (NSView* input in inputs) {
            if (![input isKindOfClass:NSComboBox.class] || typing(input)) {
                continue;
            }
            NSComboBox* combo = (NSComboBox*)input;
            if ([combo.identifier isEqualToString:@"kind"] && (relationship ? line_kinds : kinds)) {
                set_items(combo, relationship ? _choices.relationship_kinds : _choices.kinds);
            }
            if ([combo.identifier isEqualToString:@"shape"] && shapes) {
                set_items(combo, _choices.shapes);
            }
        }
    }
    [self offerMultiplicities];
}

/// The ends' multiplicity lists: what the shown line's kind offers (er:relates' crow's feet).
- (void)offerMultiplicities
{
    const auto& offered = dd::host::multiplicity_choices(
        _choices, _relationship ? _relationship->kind : std::string());
    for (NSView* input in _relationshipInputs) {
        if ([input isKindOfClass:NSComboBox.class] && !typing(input)
            && ([input.identifier isEqualToString:@"source-multiplicity"] ||
                [input.identifier isEqualToString:@"target-multiplicity"])) {
            set_items((NSComboBox*)input, offered);
        }
    }
}

- (void)showFields:(const std::optional<ElementFields>&)shown
{
    bool same = shown && _element && shown->id == _element->id;
    _element = shown;
    _relationship.reset(); // the panel shows one element, one relationship or nothing
    _elementStack.hidden = !shown;
    _relationshipStack.hidden = YES;
    self.hidden = !shown;
    if (!shown) {
        [self outlineRefusedFields]; // a hidden panel keeps no outlines
        return;
    }
    _filling = YES;
    _title.stringValue = ns(shown->id);
    fill(element_fields(), _elementInputs, *shown, same);
    show_hint(_elementStack, shown->facts_hint);
    [self showFactPickers:shown->fact_pickers facts:shown->facts];
    // A port's style editor offers its side, and a frame's or a UML
    // container's its body's fill; another
    // element's does not.
    for (NSView* input in _elementInputs) {
        if ([input isKindOfClass:DDStyleEditor.class]) {
            [(DDStyleEditor*)input showPortKeys:shown->port];
            [(DDStyleEditor*)input showBodyKeys:shown->body];
        }
    }
    _filling = NO;
    [self outlineRefusedFields];
}

/// The pickers of the element shown under its Facts field, set to what `facts` says.
- (void)showFactPickers:(const std::vector<dd::host::FactPicker>&)pickers
                  facts:(const std::string&)facts
{
    NSStackView* stack = nil;
    for (NSView* view in _elementStack.arrangedSubviews) {
        if ([view.identifier isEqualToString:@"fact-pickers"]) {
            stack = (NSStackView*)view;
        }
    }
    if (!stack) {
        return;
    }
    if (pickers != _pickersShown && _picking) {
        // Not under the pop-up that picked, which would be removed while it sends: once it returns.
        const bool scheduled = _pendingPickers.has_value();
        _pendingPickers.emplace(pickers, facts);
        if (!scheduled) {
            __weak DDInspector* weakSelf = self;
            dispatch_async(dispatch_get_main_queue(), ^{ [weakSelf showPendingPickers]; });
        }
        return;
    }
    _pendingPickers.reset(); // shown now, so nothing older is left to show
    if (pickers != _pickersShown) {
        for (NSView* view in [stack.arrangedSubviews copy]) {
            [view removeFromSuperview];
        }
        for (const auto& picker : pickers) {
            DDChoicePopUp* popup = [[DDChoicePopUp alloc] initWithFrame:NSZeroRect pullsDown:NO];
            NSMutableArray<NSString*>* values = [NSMutableArray array];
            for (const auto& c : picker.choices) {
                [values addObject:ns(c.value)];
                // Through the menu, as the field pop-ups do, so `values` stays in step with the
                // items.
                [popup.menu addItemWithTitle:ns(c.label) action:nil keyEquivalent:@""];
            }
            popup.values = values;
            popup.font = [NSFont systemFontOfSize:12];
            popup.identifier = [@"fact." stringByAppendingString:ns(picker.fact)];
            popup.toolTip = ns(picker.description);
            popup.target = self;
            popup.action = @selector(pickFact:);
            NSStackView* row =
                [NSStackView stackViewWithViews:@[ small_label(ns(picker.fact)), popup ]];
            row.orientation = NSUserInterfaceLayoutOrientationHorizontal;
            row.spacing = 6;
            [stack addArrangedSubview:row];
            [row.widthAnchor constraintEqualToAnchor:stack.widthAnchor].active = YES;
        }
        _pickersShown = pickers;
    }
    stack.hidden = pickers.empty();
    for (NSStackView* row in stack.arrangedSubviews) {
        DDChoicePopUp* popup = (DDChoicePopUp*)row.arrangedSubviews.lastObject;
        std::string fact = str([popup.identifier substringFromIndex:5]);
        // Selects the value written (the list always has it), or none when nothing is.
        NSUInteger at = [popup.values indexOfObject:ns(dd::host::facts_field_value(facts, fact))];
        if (at == NSNotFound) {
            [popup selectItem:nil];
        } else {
            [popup selectItemAtIndex:(NSInteger)at];
        }
    }
}

/// The pickers a pick left to show, once the pop-up that picked has returned.
- (void)showPendingPickers
{
    if (!_pendingPickers) {
        return;
    }
    auto [later, text] = std::move(*_pendingPickers);
    _pendingPickers.reset();
    [self showFactPickers:later facts:text];
}

/// Picking an element in a fact's pop-up sets that fact's line in the Facts field and commits.
- (void)pickFact:(DDChoicePopUp*)sender
{
    if (_filling || !_element) {
        return;
    }
    NSInteger at = sender.indexOfSelectedItem;
    if (at < 0 || (NSUInteger)at >= sender.values.count) {
        return;
    }
    const std::string fact = str([sender.identifier substringFromIndex:5]);
    const std::string value = str(sender.values[(NSUInteger)at]);
    for (NSView* input in _elementInputs) {
        if (![input.identifier isEqualToString:@"facts"]) {
            continue;
        }
        setValue(input, ns(dd::host::with_fact(str(valueOf(input)), fact, value)), false);
        _picking = YES; // the commit leaves the pop-ups as they are (showFactPickers:facts:)
        [self commit:input];
        _picking = NO;
        return;
    }
}

- (void)showRelationshipFields:(const std::optional<RelationshipFields>&)shown
{
    bool same = shown && _relationship && shown->id == _relationship->id;
    _relationship = shown;
    _element.reset();
    _relationshipStack.hidden = !shown;
    _elementStack.hidden = YES;
    self.hidden = !shown;
    if (!shown) {
        [self outlineRefusedFields]; // a hidden panel keeps no outlines
        return;
    }
    _filling = YES;
    std::string title = shown->source + " " + dd::host::written_arrow(*shown) + " " + shown->target;
    if (!shown->name.empty()) {
        title = shown->name + " = " + title;
    }
    _title.stringValue = ns(title);
    fill(relationship_fields(), _relationshipInputs, *shown, same);
    show_hint(_relationshipStack, shown->facts_hint);
    [self offerMultiplicities];
    _filling = NO;
    [self outlineRefusedFields];
}

- (void)commit:(id)sender
{
    if (_filling) {
        return;
    }
    if (_element && self.onCommit) {
        ElementFields out;
        if (typed(element_fields(), _elementInputs, *_element, out)) {
            self.onCommit(out);
        }
    } else if (_relationship && self.onCommitRelationship) {
        RelationshipFields out;
        if (typed(relationship_fields(), _relationshipInputs, *_relationship, out)) {
            self.onCommitRelationship(out);
        }
    }
    // A refused commit keeps the typed text: it stays outlined.
    [self outlineRefusedFields];
}

/// Outlines the fields of the shown panel the edit as typed would refuse.
- (void)outlineRefusedFields
{
    _invalid = ::check(element_fields(), _elementInputs, _element, self.checkElement);
    auto relationship = ::check(
        relationship_fields(), _relationshipInputs, _relationship, self.checkRelationship);
    _invalid.insert(_invalid.end(), relationship.begin(), relationship.end());
}

- (std::vector<dd::editor::FieldProblem>)invalidFields
{
    return _invalid;
}

/// Typing in a field outlines it while the edit would be refused.
- (void)controlTextDidChange:(NSNotification*)note
{
    if (!_filling) {
        [self outlineRefusedFields];
    }
}

/// Leaving a field after typing commits it, as Return does; Escape puts it back.
- (void)controlTextDidEndEditing:(NSNotification*)note
{
    [self commit:note.object];
}

/// Picking an entry of a combo box's list applies it at once.
- (void)comboBoxSelectionDidChange:(NSNotification*)note
{
    if (_filling) {
        return;
    }
    NSComboBox* combo = note.object;
    id picked = combo.objectValueOfSelectedItem;
    if (![picked isKindOfClass:NSString.class]) {
        return;
    }
    // The field shows the entry only after this notification; set it so commit reads it.
    combo.stringValue = picked;
    [self commit:combo];
}

/// Tags (or classifiers) already used in the document, for the token field to complete.
- (NSArray*)tokenField:(NSTokenField*)tokenField
    completionsForSubstring:(NSString*)substring
               indexOfToken:(NSInteger)tokenIndex
        indexOfSelectedItem:(NSInteger*)selectedIndex
{
    NSMutableArray<NSString*>* out = [NSMutableArray array];
    const auto& used = [tokenField.identifier isEqualToString:@"classifiers"] ? _choices.classifiers
                                                                              : _choices.tags;
    for (const auto& tag : used) {
        NSString* t = ns(tag);
        if (substring.length == 0 ||
            [t rangeOfString:substring options:NSCaseInsensitiveSearch | NSAnchoredSearch].location
                == 0) {
            [out addObject:t];
        }
    }
    if (selectedIndex) {
        *selectedIndex = out.count ? 0 : -1;
    }
    return out;
}

- (BOOL)control:(NSControl*)control textView:(NSTextView*)textView doCommandBySelector:(SEL)command
{
    if (command != @selector(cancelOperation:)) {
        return NO;
    }
    if (_element) {
        for (std::size_t i = 0; i < element_fields().size(); ++i) {
            if (_elementInputs[i] == control) {
                setValue(control, ns((*_element).*(element_fields()[i].member)), false);
            }
        }
    } else if (_relationship) {
        for (std::size_t i = 0; i < relationship_fields().size(); ++i) {
            if (_relationshipInputs[i] == control) {
                setValue(control, ns((*_relationship).*(relationship_fields()[i].member)), false);
            }
        }
    } else {
        return NO;
    }
    [self.window makeFirstResponder:nil];
    return YES;
}

- (BOOL)enterField:(NSString*)key to:(NSString*)value
{
    if (self.hidden) {
        return NO;
    }
    NSArray<NSView*>* inputs = _element ? _elementInputs
        : _relationship                 ? _relationshipInputs
                                        : nil;
    for (NSView* input in inputs) {
        if (![input.identifier isEqualToString:key]) {
            continue;
        }
        bool text =
            [input isKindOfClass:NSTextField.class] && ![input isKindOfClass:NSTokenField.class];
        if (!text && ![input isKindOfClass:DDTextArea.class]) {
            return NO; // a text field or a text view
        }
        setValue(input, value, false);
        [self outlineRefusedFields]; // as typing it does
        return YES;
    }
    return NO;
}

- (BOOL)setField:(NSString*)key to:(NSString*)value
{
    if (self.hidden) {
        return NO;
    }
    NSArray<NSView*>* inputs = _element ? _elementInputs
        : _relationship                 ? _relationshipInputs
                                        : nil;
    NSString* styleKey = [key hasPrefix:@"style."] ? [key substringFromIndex:6] : nil;
    if ([key hasPrefix:@"fact."]) {
        // As its pop-up under the Facts field sets it; a value it does not list is refused.
        if (!_element) {
            return NO;
        }
        for (NSView* view in _elementStack.arrangedSubviews) {
            if (![view.identifier isEqualToString:@"fact-pickers"]) {
                continue;
            }
            for (NSStackView* row in ((NSStackView*)view).arrangedSubviews) {
                DDChoicePopUp* popup = (DDChoicePopUp*)row.arrangedSubviews.lastObject;
                if (![popup.identifier isEqualToString:key]) {
                    continue;
                }
                NSUInteger at = [popup.values indexOfObject:value];
                if (at == NSNotFound) {
                    return NO;
                }
                // As a click picks: nothing to commit when its entry is already the one.
                if (popup.indexOfSelectedItem == (NSInteger)at) {
                    return YES;
                }
                [popup selectItemAtIndex:(NSInteger)at];
                [self pickFact:popup];
                // The pop-up has returned, so its entries are rebuilt now rather than on the next
                // turn of the run loop: the next step sees them as a person would.
                [self showPendingPickers];
                return YES;
            }
        }
        return NO;
    }
    for (NSView* input in inputs) {
        if (styleKey) {
            if ([input isKindOfClass:DDStyleEditor.class]) {
                return [(DDStyleEditor*)input setKey:styleKey to:value];
            }
            continue;
        }
        if (![input.identifier isEqualToString:key]) {
            continue;
        }
        if ([input isKindOfClass:DDChoicePopUp.class]
            && ![((DDChoicePopUp*)input).values containsObject:value]) {
            return NO;
        }
        setValue(input, value, false);
        [self commit:input];
        return YES;
    }
    return NO;
}

@end
