#import "DDDocument+Internal.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#import "DDAddPanel.h"
#import "DDCanvasView.h"
#import "DDInspector.h"
#import "DDStepsPanel.h"
#import "DDStylePanel.h"
#import "DDSyntax.h"
#import "DDTextCompletion.h"
#import "DDTextFolds.h"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/model/views.hpp"
#include "host/document.hpp"
#include "host/libraries.hpp"
#include "host/settings.hpp"

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

// The grid is the person's preference, for every document: whether it shows and its step in
// diagram units. Not in the text, which stays the drawing alone.
NSString* const kShowGrid = @"DDShowGrid";
NSString* const kGridSize = @"DDGridSize";

constexpr double kDefaultGridSize = 10;

double grid_size()
{
    double size = [NSUserDefaults.standardUserDefaults doubleForKey:kGridSize];
    return std::isfinite(size) && size > 0 ? size : kDefaultGridSize;
}

// Format Document's indent size, the person's preference for every document.
NSString* const kIndentSize = @"DDIndentSize";

int indent_size()
{
    NSInteger size = [NSUserDefaults.standardUserDefaults integerForKey:kIndentSize];
    return size >= dd::dsl::kMinIndentSize && size <= dd::dsl::kMaxIndentSize
        ? static_cast<int>(size)
        : dd::dsl::kDefaultIndentSize;
}

// Format Document's Wrap Properties choice: the key of one of host::kWrapChoices.
NSString* const kFormatWrap = @"DDFormatWrap";

const dd::host::WrapChoice& wrap_choice()
{
    NSString* key = [NSUserDefaults.standardUserDefaults stringForKey:kFormatWrap];
    const dd::host::WrapChoice* choice = key ? dd::host::find_wrap(key.UTF8String) : nullptr;
    return choice ? *choice : dd::host::kWrapChoices[0];
}

// Check Notation: whether the text's diagnostics include the notation check's warnings.
NSString* const kCheckNotation = @"DDCheckNotation";

bool check_notation() { return [NSUserDefaults.standardUserDefaults boolForKey:kCheckNotation]; }

// Format Document's Group Statements switch, off until it is turned on.
NSString* const kFormatGroup = @"DDFormatGroup";

bool group_statements() { return [NSUserDefaults.standardUserDefaults boolForKey:kFormatGroup]; }

// Alignment guides are the person's preference too, on until they turn them off.
NSString* const kSnapToGuides = @"DDSnapToGuides";

/// Whether drags line up with alignment guides: on unless the person turned them off.
BOOL snap_to_guides()
{
    NSUserDefaults* defaults = NSUserDefaults.standardUserDefaults;
    return [defaults objectForKey:kSnapToGuides] == nil || [defaults boolForKey:kSnapToGuides];
}

} // namespace

namespace dd::mac {

NSString* const kGridChanged = @"DDGridChanged";
NSString* const kGuidesChanged = @"DDGuidesChanged";

double shown_grid_step()
{
    return [NSUserDefaults.standardUserDefaults boolForKey:kShowGrid] ? grid_size() : 0;
}

} // namespace dd::mac

using dd::mac::kGridChanged;
using dd::mac::kGuidesChanged;
using dd::mac::shown_grid_step;

@implementation DDDocument

+ (BOOL)autosavesInPlace
{
    return YES;
}

// ── Reading and writing ──

- (BOOL)readFromData:(NSData*)data ofType:(NSString*)type error:(NSError**)error
{
    NSString* text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    if (!text) {
        if (error) {
            *error = [NSError errorWithDomain:NSCocoaErrorDomain
                                         code:NSFileReadCorruptFileError
                                     userInfo:nil];
        }
        return NO;
    }
    _loadedText = text;
    if (_textView) {
        [self loadText:text];
    }
    return YES;
}

- (NSData*)dataOfType:(NSString*)type error:(NSError**)error
{
    NSString* text = _textView ? _textView.string : (_loadedText ?: self.initialText ?: @"");
    return [text dataUsingEncoding:NSUTF8StringEncoding];
}

// ── Session ──

- (void)loadText:(NSString*)text
{
    // Libraries resolve as the CLI does: lockfile, cache, built-ins, draw.io sets.
    NSString* path = self.fileURL.path
        ?: [NSFileManager.defaultManager.currentDirectoryPath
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

- (BOOL)textView:(NSTextView*)view
    shouldChangeTextInRange:(NSRange)range
          replacementString:(NSString*)string
{
    if (!_applying) {
        [_completion willReplaceRange:range with:string];
    }
    return YES;
}

- (BOOL)textView:(NSTextView*)view doCommandBySelector:(SEL)selector
{
    return [_completion doCommandBySelector:selector];
}

- (void)textDidChange:(NSNotification*)note
{
    DDColourSyntax(_textView);
    [_folds textDidChange];
    [_completion textChanged:_applying];
    if (_applying) {
        return;
    }
    [_timer invalidate];
    _timer = [NSTimer scheduledTimerWithTimeInterval:0.06
                                             repeats:NO
                                               block:^(NSTimer*) { [self syncFromText]; }];
}

- (void)syncFromText
{
    [_timer invalidate]; // what it would read is read now, so it must not refresh again later
    _timer = nil;
    std::string text = _textView.string.UTF8String;
    _doc->set_text(text);
    [self refresh];
}

/// The views, the canvas and the status line, from the session.
- (void)refresh
{
    // Check Notation is every document's: follow it here, whichever window turned it on or off.
    _doc->session().set_check_notation(check_notation());
    auto refreshed = _doc->refresh();
    const auto& views = _doc->views();
    [_views removeAllItems];
    for (const auto& view_id : views) {
        [_views addItemWithTitle:ns("view " + view_id)];
    }
    if (!_doc->view().empty()) {
        [_views
            selectItemAtIndex:std::find(views.begin(), views.end(), _doc->view()) - views.begin()];
    }
    _views.enabled = views.size() > 1; // nothing to choose between with one view
    if (refreshed.render) {
        [_canvas showRender:*refreshed.render];
    } else {
        [_canvas clear];
    }
    [self inspect];
    _marks = DDMarkDiagnostics(_textView, _doc->text(), _doc->session().parsed().diagnostics);
    _summary = ns(refreshed.status);
    _showingMark = NO;
    [self flash:_summary sticky:YES];
    [self showCaretDiagnostic];
}

/// The properties panel shows the one selected element or relationship, as the text has it now;
/// with nothing selected, the document's theme and styles; with several, a note saying so.
- (void)inspect
{
    dd::editor::Selection selection = _canvas.selection;
    std::optional<dd::host::ElementFields> element;
    std::optional<dd::host::RelationshipFields> relationship;
    if (selection.elements.size() == 1 && selection.relationships.empty()) {
        element = _doc->fields(selection.elements[0]);
    } else if (selection.relationships.size() == 1 && selection.elements.empty()) {
        relationship = _doc->relationship_fields(selection.relationships[0]);
    }
    if (element || relationship) {
        [_inspector setChoices:_doc->choices()];
    }
    [_inspector showSwatches:element || relationship ? _doc->style_swatches(selection)
                                                     : std::vector<dd::editor::StyleSwatch> { }];
    if (relationship) {
        [_inspector showRelationshipFields:relationship];
    } else {
        [_inspector showFields:element];
    }
    std::size_t selected = selection.elements.size() + selection.relationships.size();
    std::optional<dd::host::DocumentFields> document;
    if (selected == 0) {
        document = dd::host::document_fields(_doc->session().model(), _doc->view());
    }
    if (document) {
        [_stylePanel setChoices:_doc->choices()];
    }
    [_stylePanel showFields:document];
    // A view of a scenario shows its steps below, whatever is selected.
    bool scenario = !_doc->scenario().empty();
    [_steps showSteps:scenario ? std::optional(_doc->steps()) : std::nullopt
            templates:_doc->step_templates()];
    bool note = !element && !relationship && !document;
    _panelNote.superview.hidden = !note;
    if (note) {
        _panelNote.stringValue = selected > 1
            ? [NSString stringWithFormat:@"%zu items selected. Select one element or "
                                         @"relationship to edit its properties.",
                  selected]
            : @"Nothing to edit here.";
    }
}

/// The status line shows the message of the diagnostic under the caret, if there is one.
- (void)showCaretDiagnostic
{
    NSUInteger caret = _textView.selectedRange.location;
    for (const auto& m : _marks) {
        if (caret >= m.range.location && caret <= NSMaxRange(m.range)) {
            [self flash:[(m.error ? @"error: " : @"warning: ") stringByAppendingString:m.message]
                 sticky:YES];
            _showingMark = YES;
            return;
        }
    }
    if (_showingMark) {
        [self flash:_summary sticky:YES];
    }
    _showingMark = NO;
}

- (void)textViewDidChangeSelection:(NSNotification*)note
{
    [_folds selectionDidChange];
    [_completion selectionDidChange];
    [self showCaretDiagnostic];
}

- (void)flash:(NSString*)text sticky:(BOOL)sticky
{
    _status.stringValue = text ?: @"";
    _status.textColor = [text containsString:@"error"] || [text hasPrefix:@"Layout failed"]
        ? NSColor.systemRedColor
        : NSColor.secondaryLabelColor;
}

- (void)viewChosen:(id)sender
{
    NSInteger i = _views.indexOfSelectedItem;
    if (i >= 0 && i < (NSInteger)_doc->views().size()) {
        _doc->choose_view(_doc->views()[i]);
    }
    [self refresh];
}

/// Applies a session update to the text view as one undoable change.
/// Applies a document change to the text view as one undo step.
- (void)apply:(const dd::Result<std::optional<dd::host::Change>>&)result
       before:(const std::string&)before
{
    if (!result) {
        return [self flash:ns(result.error().message) sticky:NO];
    }
    if (!*result) {
        return;
    }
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
    if (!change.renamed_lines.empty()) {
        _canvas.selection
            = dd::editor::follow_line_renames(_canvas.selection, change.renamed_lines);
    }
    [self refresh];
    if (change.note) {
        [self flash:ns(*change.note) sticky:NO];
    }
}

/// Runs a document gesture and applies its change.
- (void)change:(const std::function<dd::Result<std::optional<dd::host::Change>>()>&)run
{
    std::string before = _doc->text();
    [self apply:run() before:before];
}

- (IBAction)addShape:(id)sender
{
    if (_addPanel.hidden) {
        [self showAddPanel:YES];
    } else {
        [_addPanel focusSearch];
    }
}

- (IBAction)toggleAddPanel:(id)sender
{
    [self showAddPanel:_addPanel.hidden];
}

/// Shows or hides the Add panel, and keeps the Add button's state with it.
- (void)showAddPanel:(BOOL)shown
{
    if (!shown == _addPanel.hidden) {
        return;
    }
    [NSLayoutConstraint deactivateConstraints:shown ? _addPanelHidden : _addPanelShown];
    [NSLayoutConstraint activateConstraints:shown ? _addPanelShown : _addPanelHidden];
    _addPanel.hidden = !shown;
    _addButton.state = shown ? NSControlStateValueOn : NSControlStateValueOff;
    if (shown) {
        [_addPanel focusSearch];
    }
}

/// `value` is an Add entry's (see dd::host::AddChoice): `process`, `flowchart:loop`.
- (void)addElementOfKind:(NSString*)value
{
    std::string kind = value.UTF8String ?: "";
    std::string created;
    // A row (an ER attribute) goes into the one selected table (an entity).
    dd::editor::Selection selection = _canvas.selection;
    [self change:[&] { return _doc->add(kind, &created, selection); }];
    if (!created.empty()) {
        _canvas.selection = { { created }, { } };
    }
    [self inspect];
}

/// Edit › Add Port: a port on the element named at the text cursor or selected on the canvas.
- (IBAction)addPort:(id)sender
{
    auto element = [self elementToRename];
    if (!element) {
        [self flash:@"Select one element, or put the cursor on its name, to add a port to it"
             sticky:NO];
        return;
    }
    [self addPortTo:*element];
}

/// Adds a port to `owner` and selects it; NO when none was added.
- (BOOL)addPortTo:(const std::string&)owner
{
    std::string created;
    [self change:[&] { return _doc->add_port(owner, &created); }];
    if (created.empty()) {
        return NO;
    }
    _canvas.selection = { { created }, { } };
    [_canvas setNeedsDisplay:YES];
    [self inspect];
    return YES;
}

/// Edit › Add Provided Interface and Add Required Interface: a ball or a socket on the element
/// named at the text cursor or selected on the canvas.
- (IBAction)addProvidedInterface:(id)sender
{
    [self askAddInterface:YES];
}

- (IBAction)addRequiredInterface:(id)sender
{
    [self askAddInterface:NO];
}

- (void)askAddInterface:(BOOL)provided
{
    auto element = [self elementToRename];
    if (!element) {
        [self flash:@"Select one element or port, or put the cursor on its name, to add an "
                    @"interface to it"
             sticky:NO];
        return;
    }
    [self addInterfaceTo:*element provided:provided];
}

/// Adds an interface beside `owner`, with its provides or requires line, and selects it; NO when
/// none was added.
- (BOOL)addInterfaceTo:(const std::string&)owner provided:(BOOL)provided
{
    std::string created;
    [self change:[&] { return _doc->add_interface(owner, provided, &created); }];
    if (created.empty()) {
        return NO;
    }
    _canvas.selection = { { created }, { } };
    [_canvas setNeedsDisplay:YES];
    [self inspect];
    return YES;
}

/// Edit › Provided ⇄ Required on the selected line.
- (IBAction)switchInterfaceLine:(id)sender
{
    auto line = [self selectedLine];
    if (!line || (![self switchInterfaceLineOf:*line] && !_doc->is_interface_line(*line))) {
        [self flash:@"Select one line that provides or requires an interface to switch it"
             sticky:NO];
    }
}

/// NO when `relationship` is not a line that provides or requires an interface.
- (BOOL)switchInterfaceLineOf:(const std::string&)relationship
{
    if (!_doc->is_interface_line(relationship)) {
        return NO;
    }
    std::string before = _doc->text();
    [self change:[&] { return _doc->switch_interface_line(relationship); }];
    return _doc->text() != before;
}

// ── Views ──

static NSString* const kNameRules = @"Letters, digits and _, not starting with a digit.";

/// Asks for a name in a sheet, starting from `initial`; `done` gets what was typed.
- (void)askName:(NSString*)title
           info:(NSString*)info
           verb:(NSString*)verb
        initial:(const std::string&)initial
           then:(void (^)(NSString*))done
{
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
                      if (response == NSAlertFirstButtonReturn) {
                          done(field.stringValue);
                      }
                  }];
}

- (IBAction)newView:(id)sender
{
    [self askName:@"New View"
             info:kNameRules
             verb:@"Add"
          initial:_doc->fresh_view()
             then:^(NSString* name) { [self addViewNamed:name]; }];
}

- (IBAction)newScenario:(id)sender
{
    [self askName:@"New Sequence Diagram"
             info:kNameRules
             verb:@"Add"
          initial:_doc->fresh_scenario()
             then:^(NSString* name) { [self addScenarioNamed:name]; }];
}

- (IBAction)renameView:(id)sender
{
    [self askName:@"Rename View"
             info:kNameRules
             verb:@"Rename"
          initial:_doc->view()
             then:^(NSString* name) { [self renameViewTo:name]; }];
}

- (IBAction)removeView:(id)sender
{
    [self change:[&] { return _doc->remove_view(); }];
}

/// View › Open Inside: shows what the selected element (or the one named at the cursor) holds, in
/// a view of it, adding one when there is none.
- (IBAction)openInside:(id)sender
{
    auto element = [self elementToRename];
    if (!element) {
        [self flash:@"Select one element, or put the cursor on its name, to open what it holds"
             sticky:NO];
        return;
    }
    [self openInsideElement:*element];
}

- (void)openInsideElement:(const std::string&)element
{
    std::string before = _doc->text();
    auto change = _doc->open_inside(element);
    if (change && !*change) {
        return [self refresh]; // a view of it was there already: show it
    }
    [self apply:change before:before];
}

// ── Clear Canvas ──

/// Edit › Clear Canvas: makes the diagram empty as one undo step, asking first when there are
/// unsaved changes.
- (IBAction)clearCanvas:(id)sender
{
    [self syncPendingText];
    // Saved or untouched, undo is enough; an empty diagram has nothing to clear.
    if (!self.isDocumentEdited || _doc->text() == dd::host::Document::kEmptyText) {
        return [self clearCanvasNow];
    }
    NSAlert* alert = [[NSAlert alloc] init];
    alert.messageText = @"Clear the canvas?";
    alert.informativeText = ns(std::string(dd::host::Document::kClearDetail));
    NSButton* clear = [alert addButtonWithTitle:@"Clear"];
    clear.hasDestructiveAction = YES;
    clear.keyEquivalent = @""; // no default button: Return cannot clear, Clear takes a click
    [alert addButtonWithTitle:@"Cancel"]; // keeps NSAlert's Escape for Cancel
    __weak DDDocument* weak = self;
    [alert beginSheetModalForWindow:self.windowForSheet
                  completionHandler:^(NSModalResponse response) {
                      if (response == NSAlertFirstButtonReturn) {
                          [weak clearCanvasNow];
                      }
                  }];
}

/// Typing still waiting for its sync goes in now (a fired one-shot timer is no longer valid).
- (void)syncPendingText
{
    if (_timer.valid) {
        [self syncFromText];
    }
}

- (void)clearCanvasNow
{
    [self syncPendingText]; // the change replaces the whole text, typing included
    [self change:[&] {
        return _doc->clear();
    }]; // the refresh drops the selection, as nothing selected is left
}

// ── Formatting ──

/// Edit › Format Document: reindents the text with the chosen indent size, wraps it as Wrap
/// Properties says and groups its statements when Group Statements is on, as one undo step.
- (IBAction)formatDocument:(id)sender
{
    const int size = _scriptIndentSize > 0 ? _scriptIndentSize : indent_size();
    const dd::dsl::FormatOptions options = dd::host::format_options(size,
        _scriptWrap ? *_scriptWrap : wrap_choice(), _scriptGroup.value_or(group_statements()));
    [self syncPendingText]; // format what is typed, not what was last read
    [self change:[&] { return _doc->format(options); }];
}

- (IBAction)chooseIndentSize:(NSMenuItem*)sender
{
    [NSUserDefaults.standardUserDefaults setInteger:sender.tag forKey:kIndentSize];
}

/// Edit › Check Notation: on or off for every open document.
- (IBAction)toggleCheckNotation:(id)sender
{
    [NSUserDefaults.standardUserDefaults setBool:!check_notation() forKey:kCheckNotation];
    for (NSDocument* document in NSDocumentController.sharedDocumentController.documents) {
        if ([document isKindOfClass:DDDocument.class]) {
            [(DDDocument*)document checkNotationChanged];
        }
    }
}

/// Shows the text's diagnostics with or without the notation check, as the setting now says.
- (void)checkNotationChanged
{
    if (!_doc || _doc->session().check_notation() == check_notation()) {
        return;
    }
    [self syncPendingText]; // check what is typed
    [self refresh];
}

/// Edit › Wrap Properties: the item's tag is its choice's place in host::kWrapChoices.
- (IBAction)chooseWrap:(NSMenuItem*)sender
{
    const auto& choices = dd::host::kWrapChoices;
    if (sender.tag < 0 || static_cast<std::size_t>(sender.tag) >= std::size(choices)) {
        return;
    }
    const std::string_view key = choices[sender.tag].key;
    [NSUserDefaults.standardUserDefaults
        setObject:[[NSString alloc] initWithBytes:key.data()
                                           length:key.size()
                                         encoding:NSUTF8StringEncoding]
           forKey:kFormatWrap];
}

/// Edit › Group Statements: turns it on or off.
- (IBAction)toggleGroupStatements:(id)sender
{
    [NSUserDefaults.standardUserDefaults setBool:!group_statements() forKey:kFormatGroup];
}

- (void)addViewNamed:(NSString*)name
{
    std::string view_id = name.UTF8String;
    [self change:[&] { return _doc->add_view(view_id); }];
}

- (void)addScenarioNamed:(NSString*)name
{
    std::string scenario_id = name.UTF8String;
    [self change:[&] { return _doc->add_scenario(scenario_id); }];
}

- (void)renameViewTo:(NSString*)name
{
    std::string view_id = name.UTF8String;
    [self change:[&] { return _doc->rename_view(view_id); }];
}

// ── Renaming elements ──

/// The text cursor in UTF-8 bytes, once a text change still waiting for its sync is in, so the
/// cursor and the parse agree.
- (std::size_t)caretByte
{
    [self syncPendingText];
    return dd::byte_offset(_doc->text(), _textView.selectedRange.location);
}

/// The element Rename Element… renames (see Document::element_to_rename).
- (std::optional<std::string>)elementToRename
{
    if (!_doc) {
        return std::nullopt;
    }
    BOOL inText = self.windowForSheet.firstResponder == _textView;
    std::size_t caret = [self caretByte];
    return _doc->element_to_rename(_canvas.selection, inText, caret);
}

- (IBAction)renameElement:(id)sender
{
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
             then:^(NSString* name) { [self renameElement:id to:name]; }];
}

/// Renames an element and every reference to it; the selection follows.
- (void)renameElement:(const std::string&)element to:(NSString*)name
{
    std::string to = name.UTF8String ?: "";
    std::string renamed;
    dd::editor::Selection selection = _canvas.selection;
    [self change:[&] { return _doc->rename_element(element, to, &renamed); }];
    if (renamed.empty() || renamed == element) {
        return;
    }
    _canvas.selection = _doc->follow_rename(std::move(selection), element, renamed);
    [_canvas setNeedsDisplay:YES];
    [self inspect];
}

/// The one line selected on the canvas, which Draw as Connectors… and Draw as Line draw.
- (std::optional<std::string>)selectedLine
{
    return dd::host::selected_line(_canvas.selection);
}

- (IBAction)drawAsConnectors:(id)sender
{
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

- (IBAction)drawAsLine:(id)sender
{
    if (auto line = [self selectedLine]) {
        [self setConnectorOf:*line label:std::nullopt];
    }
}

/// Draws a line as connectors labelled `label`, or with nullopt as a line again.
- (void)setConnectorOf:(const std::string&)relationship
                 label:(const std::optional<std::string>&)label
{
    [self change:[&] { return _doc->set_connector(relationship, label); }];
}

// ── Canvas gestures ──

- (void)canvas:(DDCanvasView*)canvas didSelect:(const dd::editor::Selection&)selection
{
    [self inspect];
    // One element (or only a group) selected on the canvas: show its declaration in the text.
    auto span = _doc->revealed(selection);
    if (!span) {
        return;
    }
    const std::string& text = _doc->text();
    NSUInteger from = dd::utf16_offset(text, span->from), to = dd::utf16_offset(text, span->to);
    NSRange range = NSMakeRange(from, to - from);
    _textView.selectedRange = range;
    [_textView scrollRangeToVisible:range];
}

- (void)canvas:(DDCanvasView*)canvas
       didDrop:(const std::string&)element
           box:(const dd::Box&)box
      freeform:(BOOL)freeform
{
    [self change:[&] { return _doc->drop(element, box, freeform); }];
}

- (void)canvas:(DDCanvasView*)canvas
       didMove:(const std::vector<std::string>&)elements
            by:(const dd::Point&)offset
{
    [self change:[&] { return _doc->move(elements, offset); }];
}

- (void)canvas:(DDCanvasView*)canvas didMoveDecoration:(std::size_t)index to:(const dd::Point&)at
{
    [self change:[&] { return _doc->move_decoration(index, at); }];
}

- (void)canvas:(DDCanvasView*)canvas didResize:(const std::string&)element box:(const dd::Box&)box
{
    [self change:[&] { return _doc->resize(element, box); }];
}

- (void)canvas:(DDCanvasView*)canvas didFit:(const std::string&)element
{
    [self change:[&] { return _doc->fit({ element }); }];
}

- (IBAction)fitToContent:(id)sender
{
    std::vector<std::string> elements = _canvas.selection.elements;
    [self change:[&] { return _doc->fit(elements); }];
}

- (void)canvas:(DDCanvasView*)canvas didRotate:(const std::string&)element degrees:(double)degrees
{
    [self change:[&] { return _doc->rotate(element, degrees); }];
}

- (void)canvas:(DDCanvasView*)canvas
    didReroute:(const std::string&)relationship
        points:(const std::vector<dd::Point>&)points
{
    [self change:[&] { return _doc->reroute(relationship, points); }];
}

- (void)canvas:(DDCanvasView*)canvas
    didReparent:(const std::string&)element
           into:(const std::string&)parent
            box:(const dd::Box&)box
       freeform:(BOOL)freeform
{
    std::string after;
    [self change:[&] { return _doc->reparent(element, parent, box, freeform, &after); }];
    // The element stays selected under its new id (`edge.web` for `shop.web` moved into `edge`).
    if (!after.empty()) {
        _canvas.selection = { { after }, { } };
    }
    [self inspect];
}

- (void)canvas:(DDCanvasView*)canvas
       didJoin:(const std::string&)dropped
          onto:(const std::string&)onto
{
    std::string kept = onto, before = _doc->text();
    [self change:[&] { return _doc->join_interfaces(dropped, kept); }];
    // The interface it joined stays, selected.
    if (_doc->text() == before) {
        return;
    }
    _canvas.selection = { { kept }, { } };
    [self inspect];
}

- (void)canvas:(DDCanvasView*)canvas
    didConnect:(const std::string&)source
            to:(const std::string&)target
{
    [self change:[&] { return _doc->connect(source, target); }];
}

- (void)canvas:(DDCanvasView*)canvas
    didReconnect:(const std::string&)relationship
             end:(dd::editor::End)end
              to:(const std::string&)element
{
    std::string after;
    [self change:[&] { return _doc->reconnect(relationship, end, element, &after); }];
    // The line stays selected under its new id (a derived id follows its endpoints).
    if (!after.empty()) {
        _canvas.selection = { { }, { after } };
    }
    [self inspect];
}

- (void)canvas:(DDCanvasView*)canvas
     didRename:(const std::string&)element
            to:(const std::string&)name
{
    [self change:[&] { return _doc->rename(element, name); }];
}

- (void)canvas:(DDCanvasView*)canvas
    didRelabel:(const std::string&)relationship
            to:(const std::optional<std::string>&)label
{
    [self change:[&] { return _doc->relabel(relationship, label); }];
}

- (void)canvas:(DDCanvasView*)canvas didDelete:(const dd::editor::Selection&)selection
{
    [self change:[&] { return _doc->remove(selection); }];
}

- (void)canvas:(DDCanvasView*)canvas didSelectStep:(std::optional<std::size_t>)row
{
    [_steps selectRow:row];
}

- (void)canvas:(DDCanvasView*)canvas didEditSteps:(const dd::editor::StepGesture&)gesture
{
    // The step the edit made stays selected, on the canvas and in the steps panel.
    std::optional<std::size_t> selected;
    std::string before = _doc->text();
    auto result = _doc->edit_steps_on_canvas(gesture, &selected);
    [self apply:result before:before];
    if (!result || !*result) {
        return;
    }
    [_steps selectRow:selected];
    _canvas.selectedStep = selected;
}

- (std::optional<dd::LayoutHint>)canvas:(DDCanvasView*)canvas
                            previewDrop:(const std::string&)element
                                    box:(const dd::Box&)box
                               freeform:(BOOL)freeform
{
    return _doc->preview_drop(element, box, freeform);
}

- (std::string)canvas:(DDCanvasView*)canvas nameOf:(const std::string&)element
{
    return _doc->name_of(element);
}

- (std::string)canvas:(DDCanvasView*)canvas labelOf:(const std::string&)relationship
{
    return _doc->label_of(relationship);
}

// ── Panels ──

- (IBAction)toggleTextPane:(id)sender
{
    [self showSide:_textScroll shown:_textScroll.hidden];
}

- (IBAction)toggleProperties:(id)sender
{
    [self showSide:_inspectorScroll shown:_inspectorScroll.hidden];
}

/// Hides or shows one side of the split view, the text (`_textScroll`) or the properties
/// (`_inspectorScroll`); the canvas takes the room, and gives the side back the width it had.
- (void)showSide:(NSView*)side shown:(BOOL)shown
{
    if (side.hidden == !shown) {
        return;
    }
    BOOL text = side == _textScroll;
    NSLayoutConstraint* minimum = text ? _textMinWidth : _panelMinWidth;
    if (!shown) {
        if (CGFloat width = NSWidth(side.frame); width > 0) {
            if (text) {
                _textWidth = width;
            } else {
                _panelWidth = width;
            }
        }
        // The keys go to the canvas, not to a view no one can see.
        NSResponder* first = side.window.firstResponder;
        if ([first isKindOfClass:NSView.class] && [(NSView*)first isDescendantOf:side]) {
            [side.window makeFirstResponder:_canvas];
        }
        minimum.active = NO; // a hidden subview is collapsed: no width to keep
        side.hidden = YES;
        _split.needsLayout = YES; // and its divider goes (splitView:shouldHideDividerAtIndex:)
    } else {
        side.hidden = NO;
        minimum.active = YES;
        [_split layoutSubtreeIfNeeded];
        if (text) {
            [_split setPosition:_textWidth ofDividerAtIndex:0];
        } else {
            [_split setPosition:NSWidth(_split.bounds) - _split.dividerThickness - _panelWidth
                ofDividerAtIndex:1];
        }
    }
}

/// A hidden side takes its divider with it, as in the other shells. A hidden divider cannot be
/// dragged, so a side comes back only through showSide:, which restores its minimum width.
- (BOOL)splitView:(NSSplitView*)splitView shouldHideDividerAtIndex:(NSInteger)index
{
    if (splitView != _split) {
        return NO;
    }
    return index == 0 ? _textScroll.hidden : _inspectorScroll.hidden;
}

// ── Grid ──

- (IBAction)toggleGrid:(id)sender
{
    [NSUserDefaults.standardUserDefaults setBool:shown_grid_step() == 0 forKey:kShowGrid];
    [NSNotificationCenter.defaultCenter postNotificationName:kGridChanged object:nil];
}

- (IBAction)chooseGridSize:(NSMenuItem*)sender
{
    [NSUserDefaults.standardUserDefaults setDouble:sender.tag forKey:kGridSize];
    // Choosing a size is asking for the grid.
    [NSUserDefaults.standardUserDefaults setBool:YES forKey:kShowGrid];
    [NSNotificationCenter.defaultCenter postNotificationName:kGridChanged object:nil];
}

- (void)gridChanged:(NSNotification*)note
{
    if (_canvas.scripted) {
        return; // a test script sets its own grid
    }
    _canvas.grid = shown_grid_step();
    _gridButton.state = _canvas.grid > 0 ? NSControlStateValueOn : NSControlStateValueOff;
}

// ── Guides ──

- (IBAction)toggleGuides:(id)sender
{
    [NSUserDefaults.standardUserDefaults setBool:!snap_to_guides() forKey:kSnapToGuides];
    [NSNotificationCenter.defaultCenter postNotificationName:kGuidesChanged object:nil];
}

- (void)guidesChanged:(NSNotification*)note
{
    if (_canvas.scripted) {
        return; // a test script sets its own
    }
    _canvas.guides = snap_to_guides();
}

- (BOOL)validateUserInterfaceItem:(id<NSValidatedUserInterfaceItem>)item
{
    if (item.action == @selector(addShape:)) {
        return YES;
    }
    if (item.action == @selector(toggleTextPane:) || item.action == @selector(toggleProperties:)) {
        NSView* side = item.action == @selector(toggleTextPane:) ? _textScroll : _inspectorScroll;
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state
                = side.hidden ? NSControlStateValueOff : NSControlStateValueOn;
        }
        return YES;
    }
    if (item.action == @selector(toggleGrid:)) {
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state
                = shown_grid_step() > 0 ? NSControlStateValueOn : NSControlStateValueOff;
        }
        return YES;
    }
    if (item.action == @selector(toggleGuides:)) {
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state
                = snap_to_guides() ? NSControlStateValueOn : NSControlStateValueOff;
        }
        return YES;
    }
    if (item.action == @selector(fitToContent:)) {
        return !_canvas.selection.elements.empty();
    }
    // Rename Element… stays enabled: with nothing to rename it says how to pick an element.
    if (item.action == @selector(renameElement:) || item.action == @selector(addPort:)
        || item.action == @selector(addProvidedInterface:)
        || item.action == @selector(addRequiredInterface:)
        || item.action == @selector(openInside:)) {
        return _doc != nullptr;
    }
    // Draw as Connectors… stays enabled: with no line selected it says how to pick one.
    if (item.action == @selector(drawAsConnectors:)) {
        return _doc != nullptr;
    }
    if (item.action == @selector(switchInterfaceLine:)) {
        auto line = _doc ? [self selectedLine] : std::nullopt;
        return line && _doc->is_interface_line(*line);
    }
    if (item.action == @selector(drawAsLine:)) {
        auto line = _doc ? [self selectedLine] : std::nullopt;
        return line && _doc->connector_label(*line).has_value();
    }
    if (item.action == @selector(removeView:)) {
        return _doc && _doc->views().size() > 1; // a document keeps one view
    }
    if (item.action == @selector(formatDocument:)) {
        return _doc != nullptr;
    }
    if (item.action == @selector(chooseIndentSize:)) {
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state
                = item.tag == indent_size() ? NSControlStateValueOn : NSControlStateValueOff;
        }
        return YES;
    }
    if (item.action == @selector(toggleCheckNotation:)) {
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state
                = check_notation() ? NSControlStateValueOn : NSControlStateValueOff;
        }
        return YES;
    }
    if (item.action == @selector(chooseWrap:)) {
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state = item.tag >= 0
                    && static_cast<std::size_t>(item.tag) < std::size(dd::host::kWrapChoices)
                    && &dd::host::kWrapChoices[item.tag] == &wrap_choice()
                ? NSControlStateValueOn
                : NSControlStateValueOff;
        }
        return YES;
    }
    if (item.action == @selector(toggleGroupStatements:)) {
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state
                = group_statements() ? NSControlStateValueOn : NSControlStateValueOff;
        }
        return YES;
    }
    if (item.action == @selector(chooseGridSize:)) {
        if ([(id)item isKindOfClass:NSMenuItem.class]) {
            ((NSMenuItem*)item).state
                = item.tag == grid_size() ? NSControlStateValueOn : NSControlStateValueOff;
        }
        return YES;
    }
    return [super validateUserInterfaceItem:item];
}

- (IBAction)zoomIn:(id)sender
{
    _canvas.zoom = _canvas.zoom * 1.25;
}
- (IBAction)zoomOut:(id)sender
{
    _canvas.zoom = _canvas.zoom / 1.25;
}
- (IBAction)zoomActual:(id)sender
{
    _canvas.zoom = 1;
}
- (IBAction)zoomToFit:(id)sender
{
    [_canvas zoomToFit];
}

@end
