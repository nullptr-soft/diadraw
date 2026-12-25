// DDDocument driven by the gesture scripts (DIADRAW_SCRIPT in main.mm): -runScript: hands the
// shared interpreter (diadraw/canvas/script.hpp) a shell over the document's views.

#import "DDDocument+Internal.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/canvas/script.hpp"

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

/// What the gesture scripts' shell drives, which -runScript: hands it (the shell is below the
/// category; the methods it calls are declared in DDDocument+Internal.h).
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

} // namespace

@implementation DDDocument (Scripts)

// ── Scripted tests ──

/// Sends a mouse event to the canvas at a point in its own coordinates.
- (void)mouse:(NSEventType)type
           at:(NSPoint)p
       clicks:(NSInteger)clicks
        flags:(NSEventModifierFlags)flags
{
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
    if (type == NSEventTypeLeftMouseDown) {
        [_canvas mouseDown:e];
    } else if (type == NSEventTypeLeftMouseDragged) {
        [_canvas mouseDragged:e];
    } else {
        [_canvas mouseUp:e];
    }
}

- (dd::host::Document&)hostDocument
{
    return *_doc;
}

- (NSString*)runScript:(NSString*)script
{
    [self syncFromText];
    // The script never activates the app, so keystrokes meant for other apps cannot reach it; in
    // turn, focus changes must not close a field the script opened.
    _canvas.scripted = YES;
    // Scripts start without the grid, whatever the person chose; `grid <step>` shows it.
    _canvas.grid = 0;
    // Each step is its own undo group, as each gesture is its own event in real use.
    self.undoManager.groupsByEvent = NO;
    const std::string log = run_document_script(
        ScriptParts {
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

@end

// ── Gesture scripts ──

namespace {

NSPoint ns_point(dd::Point p) { return NSMakePoint(p.x, p.y); }
std::string utf8(NSString* s) { return s.UTF8String ?: ""; }

/// The modifiers as AppKit reports them: Command adds to the selection, Option places a drop by
/// its neighbours.
NSEventModifierFlags flags_of(dd::canvas::Modifiers m)
{
    NSEventModifierFlags flags = 0;
    if (m.shift) {
        flags |= NSEventModifierFlagShift;
    }
    if (m.snap) {
        flags |= NSEventModifierFlagOption;
    }
    if (m.toggle) {
        flags |= NSEventModifierFlagCommand;
    }
    return flags;
}

/// The document window's side of the shared interpreter (diadraw/canvas/script.hpp).
class DocumentScriptShell final : public dd::canvas::CanvasScriptShell {
public:
    explicit DocumentScriptShell(const ScriptParts& parts)
        : p_(parts)
    {
    }

    std::vector<std::string> views() override { return doc().views(); }
    std::string current_view() override { return doc().view(); }
    void choose_view(const std::string& id) override
    {
        doc().choose_view(id);
        [p_.document refresh];
    }

    void press(dd::Point at, int clicks, dd::canvas::Modifiers m) override
    {
        [p_.document mouse:NSEventTypeLeftMouseDown
                        at:ns_point(at)
                    clicks:clicks
                     flags:flags_of(m)];
    }
    void drag_to(dd::Point at, dd::canvas::Modifiers m) override
    {
        [p_.document mouse:NSEventTypeLeftMouseDragged at:ns_point(at) clicks:1 flags:flags_of(m)];
    }
    void release(dd::Point at, dd::canvas::Modifiers m) override
    {
        [p_.document mouse:NSEventTypeLeftMouseUp at:ns_point(at) clicks:1 flags:flags_of(m)];
    }
    bool commit_editing(const std::string& text) override
    {
        return [p_.canvas commitEditing:ns(text)];
    }
    void select_all() override { [p_.canvas selectAll:nil]; }
    void delete_selection() override { [p_.canvas delete:nil]; }
    void set_grid(double step) override { p_.canvas.grid = step; }
    void set_guides(bool on) override { p_.canvas.guides = on; }

    void undo() override
    {
        [p_.document.undoManager undo];
        [p_.document syncFromText];
    }
    void redo() override
    {
        [p_.document.undoManager redo];
        [p_.document syncFromText];
    }
    bool add_element(const std::string& kind) override
    {
        if (!dd::host::is_add_choice(kind)) {
            return false;
        }
        [p_.document addElementOfKind:ns(kind)];
        return true;
    }
    bool add_port(const std::string& element) override { return [p_.document addPortTo:element]; }
    bool add_interface(const std::string& element, bool provided) override
    {
        return [p_.document addInterfaceTo:element provided:provided];
    }
    bool switch_interface_line(const std::string& relationship) override
    {
        return [p_.document switchInterfaceLineOf:relationship];
    }
    std::string suggested_connector_label(const std::string& relationship) override
    {
        return doc().suggested_connector_label(relationship);
    }
    void set_connector(
        const std::string& relationship, const std::optional<std::string>& label) override
    {
        [p_.document setConnectorOf:relationship label:label];
    }
    void open_inside(const std::string& element) override
    {
        [p_.document openInsideElement:element];
    }
    void new_view(const std::string& name) override { [p_.document addViewNamed:ns(name)]; }
    void new_scenario(const std::string& name) override { [p_.document addScenarioNamed:ns(name)]; }
    void rename_view(const std::string& name) override { [p_.document renameViewTo:ns(name)]; }
    void remove_view() override { [p_.document removeView:nil]; }
    void clear_canvas() override { [p_.document clearCanvasNow]; }
    std::optional<std::string> element_at_caret() override
    {
        return or_say_why(doc().element_at([p_.document caretByte]));
    }
    std::optional<std::string> selected_element_to_rename() override
    {
        return or_say_why(
            doc().element_to_rename(canvas().selection(), false, dd::host::Document::kNoCaret));
    }
    void rename_element(const std::string& element, const std::string& name) override
    {
        [p_.document renameElement:element to:ns(name)];
    }
    void format_text() override { [p_.document formatDocument:nil]; }
    bool set_indent(int size) override
    {
        if (std::ranges::find(dd::host::kIndentSizes, size) == std::end(dd::host::kIndentSizes)) {
            return false;
        }
        *p_.indent_size = size;
        return true;
    }
    bool set_wrap(const std::string& choice) override
    {
        const dd::host::WrapChoice* wrap = dd::host::find_wrap(choice);
        if (!wrap) {
            return false;
        }
        *p_.wrap = wrap;
        return true;
    }
    void set_group(bool group) override { *p_.group = group; }

    bool type_line(const std::string& line) override
    {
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
    void place_caret(int line, int column) override
    {
        NSString* text = p_.text_view.string;
        NSUInteger at = 0;
        for (int l = 1; l < line && at < text.length; ++l) {
            NSRange nl = [text rangeOfString:@"\n"
                                     options:0
                                       range:NSMakeRange(at, text.length - at)];
            at = nl.location == NSNotFound ? text.length : NSMaxRange(nl);
        }
        at = MIN(at + static_cast<NSUInteger>(column - 1), text.length);
        [p_.canvas.window makeFirstResponder:p_.text_view];
        p_.text_view.selectedRange = NSMakeRange(at, 0);
    }
    bool type_keys(const std::string& keys) override
    {
        NSTextView* text = p_.text_view;
        [p_.canvas.window makeFirstResponder:text];
        NSString* typed = ns(keys);
        // Scripts turn off grouping by event. Keep each keys step separate from earlier typing.
        [text breakUndoCoalescing];
        [p_.document.undoManager beginUndoGrouping];
        // One key at a time, as the keyboard types them (a character beyond the BMP is one key).
        for (NSUInteger at = 0; at < typed.length;) {
            NSRange key = [typed rangeOfComposedCharacterSequenceAtIndex:at];
            [text insertText:[typed substringWithRange:key] replacementRange:text.selectedRange];
            at = NSMaxRange(key);
        }
        [p_.document.undoManager endUndoGrouping];
        return true;
    }
    bool press_text_key(const std::string& key) override
    {
        static const std::pair<const char*, SEL> kKeys[] = { { "up", @selector(moveUp:) },
            { "down", @selector(moveDown:) }, { "pageup", @selector(scrollPageUp:) },
            { "pagedown", @selector(scrollPageDown:) }, { "enter", @selector(insertNewline:) },
            { "tab", @selector(insertTab:) }, { "escape", @selector(cancelOperation:) },
            { "complete", @selector(complete:) } };
        const auto* found
            = std::ranges::find_if(kKeys, [&](const auto& k) { return key == k.first; });
        if (found == std::end(kKeys)) {
            return false;
        }
        [p_.canvas.window makeFirstResponder:p_.text_view];
        // Navigation must not leave an empty step in the undo history.
        if (key == "enter" || key == "tab") {
            [p_.text_view breakUndoCoalescing];
            [p_.document.undoManager beginUndoGrouping];
            [p_.text_view doCommandBySelector:found->second];
            [p_.document.undoManager endUndoGrouping];
        } else {
            [p_.text_view doCommandBySelector:found->second];
        }
        return true;
    }
    dd::canvas::CompletionList completions() override { return [p_.completion list]; }
    std::vector<dd::canvas::FoldMarker> folds() override
    {
        std::vector<dd::canvas::FoldMarker> markers;
        for (const auto& m : [p_.folds foldMarkers]) {
            markers.push_back({ .line = static_cast<int>(m.line), .folded = m.folded });
        }
        return markers;
    }
    bool toggle_fold(int line) override { return [p_.folds toggleLine:line]; }

    bool inspecting() override { return !p_.inspector.hidden; }
    bool set_inspector_field(const std::string& field, const std::string& value) override
    {
        return [p_.inspector setField:ns(field) to:ns(value)];
    }
    bool type_inspector_field(const std::string& field, const std::string& value) override
    {
        return [p_.inspector enterField:ns(field) to:ns(value)];
    }
    std::vector<dd::editor::FieldProblem> invalid_fields() override
    {
        return [p_.inspector invalidFields];
    }
    bool click_swatch(const std::string& tag) override
    {
        return [p_.inspector clickSwatch:ns(tag)];
    }
    bool set_style_field(const std::string& field, const std::string& value) override
    {
        return [p_.style_panel setField:ns(field) to:ns(value)];
    }

    std::vector<dd::editor::StepRow> step_rows() override { return [p_.steps shownRows]; }
    std::optional<std::size_t> selected_step() override { return [p_.steps selectedRow]; }
    std::string step_error() override { return p_.steps.error; }
    bool add_step(const std::string& label) override { return [p_.steps addTemplate:ns(label)]; }
    void select_step(std::size_t row) override { [p_.steps selectRow:row]; }
    bool type_step(std::size_t row, const std::string& text) override
    {
        return [p_.steps typeRow:row text:ns(text)];
    }
    bool press_step_button(const std::string& button) override
    {
        return [p_.steps press:ns(button)];
    }

    void toggle_text_pane() override { [p_.document toggleTextPane:nil]; }
    void toggle_properties_panel() override { [p_.document toggleProperties:nil]; }
    bool text_pane_shown() override { return !p_.text_scroll.hidden; }
    bool properties_panel_shown() override { return !p_.inspector_scroll.hidden; }
    /// The View menu's check marks are worked out from what shows (validateMenuItem:), so they
    /// agree.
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
    std::optional<std::string> or_say_why(std::optional<std::string> element)
    {
        if (!element) {
            [p_.document flash:ns(std::string(dd::host::Document::kNothingToRename)) sticky:NO];
        }
        return element;
    }
    dd::host::Document& doc() { return [p_.document hostDocument]; }

    ScriptParts p_;
};

std::string run_document_script(const ScriptParts& parts, std::string_view script)
{
    DocumentScriptShell shell(parts);
    return dd::canvas::run_script(shell, script);
}

} // namespace
