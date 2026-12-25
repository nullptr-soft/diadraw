#include "window.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

#include "automation.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/highlight.hpp"
#include "files.hpp"
#include "host/automation_ids.hpp"
#include "host/canvas_help.hpp"
#include "host/settings.hpp"
#include "host/styles.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
namespace text = winrt::Microsoft::UI::Text;
using winrt::Windows::System::VirtualKey;
using winrt::Windows::System::VirtualKeyModifiers;
using Color = winrt::Windows::UI::Color;

namespace {

    const char* kDefaultText = "model {\n  user = person \"Customer\"\n  shop = system \"Shop\"\n  "
                               "user -> shop \"browses\"\n}\n";

    constexpr Color kText { 255, 31, 31, 31 };
    constexpr Color kError { 255, 229, 52, 29 };
    constexpr Color kWarning { 255, 224, 138, 0 };

    std::optional<Color> colour_of(dd::dsl::TokenKind kind)
    {
        using K = dd::dsl::TokenKind;
        switch (kind) {
        case K::Comment:
            return Color { 255, 142, 142, 147 };
        case K::String:
            return Color { 255, 209, 47, 27 };
        case K::Number:
            return Color { 255, 194, 107, 0 };
        case K::Keyword:
            return Color { 255, 155, 35, 147 };
        case K::Kind:
            return Color { 255, 15, 127, 140 };
        case K::Definition:
            return Color { 255, 11, 79, 214 };
        case K::Operator:
        case K::Bracket:
            return Color { 255, 110, 110, 115 };
        case K::Name:
            return std::nullopt;
        }
        return std::nullopt;
    }

    /// UTF-16 offset of each UTF-8 byte offset of `text` (what the text box counts).
    std::vector<int> utf16_map(const std::string& text)
    {
        std::vector<int> map(text.size() + 1);
        int unit = 0;
        for (std::size_t i = 0; i < text.size(); ++i) {
            map[i] = unit;
            auto c = static_cast<unsigned char>(text[i]);
            if ((c & 0xC0) != 0x80) {
                unit += c >= 0xF0 ? 2 : 1;
            }
        }
        map[text.size()] = unit;
        return map;
    }

    /// The width of the bar between two panes.
    constexpr double kDividerWidth = 8;
    /// The narrowest a divider drag, or a side shown again, leaves the canvas.
    constexpr double kCanvasMin = 160;

    /// A divider in `panes`' column `column`: a bar with a grip of three dots in its middle, as on
    /// the other platforms. Dragging it sets the width of `pane`, the column beside it (on its left
    /// when `pane_on_left`, else on its right); a drag leaves the canvas in `canvas` at least 160
    /// wide.
    Grid add_divider(Grid const& panes, int32_t column, ColumnDefinition const& pane,
        ColumnDefinition const& canvas, bool pane_on_left)
    {
        Grid grip;
        grip.Background(Media::SolidColorBrush(Color { 255, 0xf3, 0xf3, 0xf3 }));
        grip.BorderBrush(Media::SolidColorBrush(Color { 255, 0xd0, 0xd0, 0xd0 }));
        grip.BorderThickness(ThicknessHelper::FromLengths(1, 0, 1, 0));
        StackPanel dots;
        dots.Spacing(4);
        dots.VerticalAlignment(VerticalAlignment::Center);
        dots.HorizontalAlignment(HorizontalAlignment::Center);
        for (int i = 0; i < 3; ++i) {
            Shapes::Ellipse dot;
            dot.Width(3);
            dot.Height(3);
            dot.Fill(Media::SolidColorBrush(Color { 255, 0x70, 0x70, 0x70 }));
            dots.Children().Append(dot);
        }
        grip.Children().Append(dots);
        // A protected property: set through its interface, since the grip is no subclass of its
        // own.
        if (auto element = grip.try_as<IUIElementProtected>()) {
            element.ProtectedCursor(winrt::Microsoft::UI::Input::InputSystemCursor::Create(
                winrt::Microsoft::UI::Input::InputSystemCursorShape::SizeWestEast));
        }
        Grid::SetColumn(grip, column);
        panes.Children().Append(grip);

        struct Drag {
            bool active = false;
            double x = 0, width = 0;
        };
        auto drag = std::make_shared<Drag>();
        // `panes` owns the grip, so the handlers hold weak references to it (no reference cycle).
        winrt::weak_ref<Grid> weak_panes = panes;
        grip.PointerPressed(
            [drag, weak_panes, pane](auto const& sender, PointerRoutedEventArgs const& e) {
                auto owner = weak_panes.get();
                if (!owner) {
                    return;
                }
                auto point = e.GetCurrentPoint(owner);
                if (!point.Properties().IsLeftButtonPressed()) {
                    return; // as the canvas: left button only
                }
                sender.as<UIElement>().CapturePointer(e.Pointer());
                *drag = { true, point.Position().X, pane.ActualWidth() };
                e.Handled(true);
            });
        grip.PointerMoved([drag, weak_panes, pane, canvas, pane_on_left](
                              auto const&, PointerRoutedEventArgs const& e) {
            auto owner = weak_panes.get();
            if (!drag->active || !owner) {
                return;
            }
            double max
                = std::max(pane.MinWidth(), pane.ActualWidth() + canvas.ActualWidth() - kCanvasMin);
            double moved = e.GetCurrentPoint(owner).Position().X - drag->x;
            double width = drag->width + (pane_on_left ? moved : -moved);
            pane.Width(GridLengthHelper::FromPixels(std::clamp(width, pane.MinWidth(), max)));
            e.Handled(true);
        });
        grip.PointerReleased([drag](auto const& sender, PointerRoutedEventArgs const& e) {
            drag->active = false;
            sender.as<UIElement>().ReleasePointerCapture(e.Pointer());
            e.Handled(true);
        });
        grip.PointerCaptureLost([drag](auto const&, auto const&) { drag->active = false; });
        return grip;
    }

} // namespace

DocumentWindow::DocumentWindow(AppActions actions, std::string path, const std::string& text)
    : actions_(std::move(actions))
    , path_(std::move(path))
{
    // Light theme: the syntax colours are chosen for a light background.
    root_.RequestedTheme(ElementTheme::Light);
    root_.Background(Media::SolidColorBrush(Color { 255, 255, 255, 255 }));
    RowDefinition bar, content, status;
    bar.Height(GridLengthHelper::Auto());
    content.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    status.Height(GridLengthHelper::Auto());
    root_.RowDefinitions().Append(bar);
    root_.RowDefinitions().Append(content);
    root_.RowDefinitions().Append(status);

    auto toolbar = build_toolbar();
    Grid::SetRow(toolbar.as<FrameworkElement>(), 0);
    root_.Children().Append(toolbar);

    // Text | canvas | side panel, with a movable divider between each two, as the macOS app's split
    // view: the text starts at 440 and never drags narrower than 280, the panel starts at 280 and
    // never drags narrower than 240, and the canvas takes whatever the window gains or loses.
    Grid panes;
    ColumnDefinition right;
    auto& left = text_side_.column;
    auto& side = panel_side_.column;
    text_side_.width = 440;
    panel_side_.width = 280;
    left.Width(GridLengthHelper::FromPixels(text_side_.width));
    left.MinWidth(280);
    text_side_.divider.Width(GridLengthHelper::FromPixels(kDividerWidth));
    right.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    panel_side_.divider.Width(GridLengthHelper::FromPixels(kDividerWidth));
    side.Width(GridLengthHelper::FromPixels(panel_side_.width));
    side.MinWidth(240);
    for (const auto& column : { left, text_side_.divider, right, panel_side_.divider, side }) {
        panes.ColumnDefinitions().Append(column);
    }
    text_.FontFamily(Media::FontFamily(L"Consolas"));
    text_.FontSize(13);
    text_.TextWrapping(TextWrapping::NoWrap);
    text_.IsSpellCheckEnabled(false);
    text_.IsTextPredictionEnabled(false);
    text_.ClipboardCopyFormat(RichEditClipboardFormat::PlainText);
    text_.BorderThickness(ThicknessHelper::FromUniformLength(0));
    ScrollViewer::SetHorizontalScrollBarVisibility(text_, ScrollBarVisibility::Auto);
    text_.Document().UndoLimit(0); // the window keeps the undo history
    // Ctrl+B is View › Show Text Pane, not bold: the text is plain.
    text_.DisabledFormattingAccelerators(DisabledFormattingAccelerators::All);
    // The fold markers in a gutter left of the text.
    Grid text_pane;
    ColumnDefinition gutter_column, text_column;
    gutter_column.Width(GridLengthHelper::Auto());
    text_column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    text_pane.ColumnDefinitions().Append(gutter_column);
    text_pane.ColumnDefinitions().Append(text_column);
    Grid::SetColumn(folds_.gutter(), 0);
    text_pane.Children().Append(folds_.gutter());
    Grid::SetColumn(text_, 1);
    text_pane.Children().Append(text_);
    Grid::SetColumn(text_pane, 0);
    panes.Children().Append(text_pane);
    text_side_.content = text_pane;
    // The canvas column: the Add panel (collapsed until Add is pressed), then the canvas.
    Grid canvas_area;
    ColumnDefinition add_column, canvas_column;
    add_column.Width(GridLengthHelper::Auto());
    canvas_column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    canvas_area.ColumnDefinitions().Append(add_column);
    canvas_area.ColumnDefinitions().Append(canvas_column);
    add_panel_.chosen = [this](const std::string& kind) { add_element(kind); };
    add_panel_.closed = [this] {
        add_panel_.show(false);
        add_button_.IsChecked(false);
    };
    Grid::SetColumn(add_panel_.root(), 0);
    canvas_area.Children().Append(add_panel_.root());
    auto canvas = canvas_.root().as<FrameworkElement>();
    Grid::SetColumn(canvas, 1);
    canvas_area.Children().Append(canvas);
    Grid::SetColumn(canvas_area, 2);
    panes.Children().Append(canvas_area);
    text_side_.grip = add_divider(panes, 1, left, right, true);
    // The side panel: the inspector, the document's theme and styles while nothing is selected, or
    // a note while several items are.
    panels_.Children().Append(inspector_.root());
    panels_.Children().Append(style_panel_.root());
    style_panel_.committed = [this](const dd::host::DocumentFields& fields) {
        sync_from_text(); // the change is computed against what is typed
        std::string before = doc_->text();
        auto op = dd::host::document_operation(doc_->session().model(), doc_->view(), fields);
        if (!op) {
            return flash(op.error().message, true);
        }
        if (*op) {
            apply(doc_->apply(**op), before);
        }
    };
    panel_note_.TextWrapping(TextWrapping::Wrap);
    panel_note_.Opacity(0.6);
    panel_note_.Margin(ThicknessHelper::FromUniformLength(12));
    panels_.Children().Append(panel_note_);
    // Below them, the steps of the scenario a sequence view draws (hidden for other views).
    panels_.Children().Append(steps_.root());
    steps_.edit = [this](dd::editor::StepEdit edit, std::optional<std::size_t> row,
                      const std::string& typed) -> std::optional<std::string> {
        std::string before = doc_->text();
        std::optional<std::size_t> selected;
        auto result = doc_->edit_steps(edit, row, typed, &selected);
        if (!result) {
            return result.error().message;
        }
        apply(result, before);
        steps_.select(selected);
        canvas_.canvas().set_selected_step(selected);
        canvas_.redraw();
        return std::nullopt;
    };
    steps_.chosen = [this](std::optional<std::size_t> row) {
        canvas_.canvas().set_selected_step(row);
        canvas_.redraw();
    };
    side_.Content(panels_);
    side_.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    side_.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    Grid::SetColumn(side_, 4);
    panes.Children().Append(side_);
    panel_side_.content = side_;
    panel_side_.grip = add_divider(panes, 3, side, right, false);
    Grid::SetRow(panes, 1);
    root_.Children().Append(panes);

    status_.Margin(ThicknessHelper::FromLengths(10, 4, 10, 4));
    status_.FontSize(12);
    status_.TextTrimming(TextTrimming::CharacterEllipsis);
    Grid::SetRow(status_, 2);
    root_.Children().Append(status_);

    // The ids the end-to-end tests find these by (host/automation_ids.hpp).
    namespace ids = dd::host::automation_id;
    set_automation_id(canvas_.root(), ids::kCanvas);
    set_automation_id(text_, ids::kTextPane);
    set_automation_id(status_, ids::kStatus);
    set_group_automation_id(inspector_.root(), ids::kInspector, "Properties");
    set_group_automation_id(steps_.root(), ids::kSteps, "Steps");

    window_.Content(root_);
    window_.AppWindow().Resize(winrt::Windows::Graphics::SizeInt32 { 1280, 800 });
    window_.AppWindow().SetIcon(wide(executable_dir() + "/DiaDraw.ico"));

    // Typing: the document follows after a short pause; Ctrl+Z / Ctrl+Y use the window's history.
    timer_ = window_.DispatcherQueue().CreateTimer();
    timer_.Interval(std::chrono::milliseconds(60));
    timer_.IsRepeating(false);
    timer_.Tick([this](auto const&, auto const&) { sync_from_text(); });
    text_.TextChanged([this](auto const&, auto const&) {
        completion_.text_changed();
        if (setting_) {
            return;
        }
        timer_.Stop();
        timer_.Start();
    });
    text_.SelectionChanged([this](auto const&, auto const&) {
        if (setting_) {
            return;
        }
        completion_.selection_changed();
        folds_.reveal_caret(true);
        show_caret_diagnostic();
    });
    text_.PreviewKeyDown([this](auto const&, KeyRoutedEventArgs const& e) {
        const bool control = key_down(VirtualKey::Control);
        if (completion_.key_down(
                e.Key(), control)) { // the list's keys while it shows, and Ctrl+Space
            e.Handled(true);
            return;
        }
        if (!control) {
            return;
        }
        if (e.Key() == VirtualKey::Z) {
            undo();
            e.Handled(true);
        } else if (e.Key() == VirtualKey::Y) {
            redo();
            e.Handled(true);
        }
    });

    // Canvas gestures become document changes.
    auto& c = canvas_.canvas().callbacks;
    c.selected = [this](const dd::editor::Selection& s) {
        inspect();
        auto span = doc_->revealed(s);
        if (!span) {
            return;
        }
        const std::string& t = doc_->text();
        auto selection = text_.Document().Selection();
        setting_ = true;
        selection.SetRange(static_cast<int>(dd::utf16_offset(t, span->from)),
            static_cast<int>(dd::utf16_offset(t, span->to)));
        selection.ScrollIntoView(text::PointOptions::None);
        setting_ = false;
        folds_.reveal_caret();
    };
    auto run = [this](auto f) {
        std::string before = doc_->text();
        apply(f(), before);
    };
    c.dropped = [this, run](const std::string& id, const dd::Box& box, bool freeform) {
        run([&] { return doc_->drop(id, box, freeform); });
    };
    c.moved = [this, run](const std::vector<std::string>& ids, const dd::Point& offset) {
        run([&] { return doc_->move(ids, offset); });
    };
    c.decoration_moved = [this, run](std::size_t index, const dd::Point& at) {
        run([&] { return doc_->move_decoration(index, at); });
    };
    c.resized = [this, run](const std::string& id, const dd::Box& box) {
        run([&] { return doc_->resize(id, box); });
    };
    c.fitted = [this, run](const std::string& id) { run([&] { return doc_->fit({ id }); }); };
    c.rotated = [this, run](const std::string& id, double degrees) {
        run([&] { return doc_->rotate(id, degrees); });
    };
    c.rerouted = [this, run](const std::string& id, const std::vector<dd::Point>& points) {
        run([&] { return doc_->reroute(id, points); });
    };
    c.connected = [this, run](const std::string& a, const std::string& b) {
        run([&] { return doc_->connect(a, b); });
    };
    c.reconnected = [this](const std::string& id, dd::editor::End end, const std::string& element) {
        std::string after, before = doc_->text();
        apply(doc_->reconnect(id, end, element, &after), before);
        // The line stays selected under its new id (a derived id follows its endpoints).
        if (!after.empty()) {
            canvas_.canvas().set_selection({ { }, { after } });
            canvas_.redraw();
            inspect();
        }
    };
    c.reparented = [this](const std::string& id, const std::string& parent, const dd::Box& box,
                       bool freeform) {
        std::string after, before = doc_->text();
        apply(doc_->reparent(id, parent, box, freeform, &after), before);
        // The element stays selected under its new id (`edge.web` for `shop.web` moved into
        // `edge`).
        if (!after.empty()) {
            canvas_.canvas().set_selection({ { after }, { } });
            canvas_.redraw();
            inspect();
        }
    };
    c.joined = [this](const std::string& dropped, const std::string& onto) {
        std::string kept = onto, before = doc_->text();
        auto joined = doc_->join_interfaces(dropped, onto);
        const bool ok = joined && *joined;
        apply(joined, before);
        // The interface it joined stays, selected.
        if (!ok) {
            return;
        }
        canvas_.canvas().set_selection({ { kept }, { } });
        canvas_.redraw();
        inspect();
    };
    c.renamed = [this, run](const std::string& id, const std::string& name) {
        run([&] { return doc_->rename(id, name); });
    };
    c.relabelled = [this, run](const std::string& id, const std::optional<std::string>& label) {
        run([&] { return doc_->relabel(id, label); });
    };
    c.deleted
        = [this, run](const dd::editor::Selection& s) { run([&] { return doc_->remove(s); }); };
    // Sequence views: a step picked on the canvas is the steps panel's row, and an edit made there
    // keeps the step it made selected in both.
    c.step_selected = [this](std::optional<std::size_t> row) { steps_.select(row); };
    c.stepped = [this](const dd::editor::StepGesture& gesture) {
        std::string before = doc_->text();
        std::optional<std::size_t> selected;
        auto result = doc_->edit_steps_on_canvas(gesture, &selected);
        apply(result, before);
        if (!result || !*result) {
            return;
        }
        steps_.select(selected);
        canvas_.canvas().set_selected_step(selected);
        canvas_.redraw();
    };

    // Inspector edits become document changes too.
    // A new id (an element's Id, a relationship's name) keeps the item selected under it. It is
    // selected before the change is applied, so the refresh that applying runs shows it at once
    // rather than hiding the inspector (and the field being typed in) for the old id.
    inspector_.committed = [this](const dd::host::ElementFields& fields) {
        sync_from_text(); // the change is computed against what is typed
        std::string before = doc_->text(), renamed;
        auto result = doc_->update(fields, &renamed);
        if (result && *result && !renamed.empty() && renamed != fields.id) {
            canvas_.canvas().set_selection({ { renamed }, { } });
        }
        apply(result, before);
    };
    inspector_.style_tag_clicked = [this](const std::string& tag) {
        sync_from_text();
        std::string before = doc_->text();
        apply(doc_->set_style_tag(canvas_.canvas().selection(), tag), before);
    };
    inspector_.committed_relationship = [this](const dd::host::RelationshipFields& fields) {
        sync_from_text();
        std::string before = doc_->text(), renamed;
        auto result = doc_->update(fields, &renamed);
        if (result && *result && !renamed.empty() && renamed != fields.id) {
            canvas_.canvas().set_selection({ { }, { renamed } });
        }
        apply(result, before);
    };
    inspector_.check = [this](const dd::host::ElementFields& fields) {
        return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem> { };
    };
    inspector_.check_relationship = [this](const dd::host::RelationshipFields& fields) {
        return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem> { };
    };

    window_.Closed([this](auto const&, auto const&) {
        end_presentation(true);
        canvas_.close();
        if (on_closed) {
            on_closed();
        }
    });
    // Reload preferences changed by another window, keeping local choices if a write failed.
    activated_ = window_.Activated(
        winrt::auto_revoke, [this](auto const&, WindowActivatedEventArgs const& e) {
            if (e.WindowActivationState() == WindowActivationState::Deactivated
                || canvas_.scripted) {
                return;
            }
            if (!keep_grid_) {
                auto grid = dd::host::read_grid();
                if (grid.visible != grid_.visible || grid.size != grid_.size) {
                    set_grid(grid);
                }
            }
            if (!keep_guides_) {
                set_guides(dd::host::read_guides());
            }
            if (!keep_check_notation_) {
                set_check_notation(dd::host::read_check_notation(), false);
            }
        });

    load(text.empty() && path_.empty() ? kDefaultText : normalize_line_breaks(text));
}

void DocumentWindow::show(bool activate)
{
    if (activate) {
        window_.Activate();
    } else {
        // A test run: never take focus, and ignore real pointer input (scripts call in directly).
        root_.IsHitTestVisible(false);
        window_.AppWindow().Show(false);
    }
}

// ── The text ──

std::string DocumentWindow::box_text() const
{
    winrt::hstring s;
    text_.Document().GetText(text::TextGetOptions::None, s);
    std::wstring w(s);
    // RichEdit ends with a paragraph mark of its own and separates lines with \r.
    if (!w.empty() && w.back() == L'\r') {
        w.pop_back();
    }
    std::replace(w.begin(), w.end(), L'\r', L'\n');
    return winrt::to_string(w);
}

void DocumentWindow::set_box_text(const std::string& t)
{
    setting_ = true;
    text_.Document().SetText(text::TextSetOptions::None, wide(t));
    setting_ = false;
}

void DocumentWindow::load(const std::string& t)
{
    std::string file = path_.empty() ? executable_dir() + "/untitled.draw" : path_;
    doc_ = std::make_unique<dd::host::Document>(t, file);
    // Another window may have turned it on or off since: the settings file has the latest.
    if (!keep_check_notation_) {
        check_notation_ = dd::host::read_check_notation();
    }
    check_notation_item_.IsChecked(check_notation_);
    doc_->session().set_check_notation(check_notation_);
    doc_->attach(canvas_.canvas());
    set_box_text(t);
    committed_ = saved_ = box_text();
    completion_.seen(committed_);
    if (committed_ != t) {
        doc_->set_text(committed_);
    }
    undo_.clear();
    redo_.clear();
    update_title();
    refresh();
}

void DocumentWindow::sync_from_text()
{
    timer_.Stop();
    std::string t = box_text();
    if (t == committed_) {
        return;
    }
    undo_.push_back(committed_);
    redo_.clear();
    committed_ = t;
    doc_->set_text(t);
    update_title();
    refresh();
}

void DocumentWindow::restore(const std::string& t)
{
    int caret = text_.Document().Selection().StartPosition();
    set_box_text(t);
    committed_ = box_text();
    completion_.seen(committed_);
    setting_ = true;
    text_.Document().Selection().SetRange(caret, caret);
    setting_ = false;
    doc_->set_text(committed_);
    update_title();
    refresh();
}

void DocumentWindow::undo()
{
    sync_from_text();
    if (undo_.empty()) {
        return;
    }
    redo_.push_back(committed_);
    std::string t = std::move(undo_.back());
    undo_.pop_back();
    restore(t);
}

void DocumentWindow::redo()
{
    sync_from_text();
    if (redo_.empty()) {
        return;
    }
    undo_.push_back(committed_);
    std::string t = std::move(redo_.back());
    redo_.pop_back();
    restore(t);
}

void DocumentWindow::apply(
    const Result<std::optional<dd::host::Change>>& result, const std::string& before)
{
    if (!result) {
        return flash(result.error().message, true);
    }
    if (!*result) {
        return;
    }
    setting_ = true;
    auto document = text_.Document();
    for (const auto& e : (*result)->edits) { // last first, so earlier offsets stay valid
        auto range = document.GetRange(static_cast<int>(dd::utf16_offset(before, e.from)),
            static_cast<int>(dd::utf16_offset(before, e.to)));
        range.SetText(text::TextSetOptions::None, wide(e.insert));
    }
    setting_ = false;
    undo_.push_back(before);
    redo_.clear();
    committed_ = box_text();
    completion_.seen(committed_);
    if (committed_ != doc_->text()) {
        restore(doc_->text()); // the box changed something; trust the document
    }
    update_title();
    // Lines named for their routes stay selected under their names.
    if (!(*result)->renamed_lines.empty()) {
        canvas_.canvas().set_selection(dd::editor::follow_line_renames(
            canvas_.canvas().selection(), (*result)->renamed_lines));
    }
    refresh();
    if ((*result)->note) {
        flash(*(*result)->note);
    }
}

void DocumentWindow::restyle()
{
    auto document = text_.Document();
    setting_ = true;
    document.BatchDisplayUpdates();
    const std::string& t = committed_;
    auto map = utf16_map(t);
    auto all = document.GetRange(0, map[t.size()] + 1);
    all.CharacterFormat().ForegroundColor(kText);
    all.CharacterFormat().Underline(text::UnderlineType::None);
    all.CharacterFormat().Hidden(text::FormatEffect::Off);
    for (const auto& token : dd::dsl::highlight(t)) {
        if (auto c = colour_of(token.kind)) {
            document.GetRange(map[token.from], map[token.to]).CharacterFormat().ForegroundColor(*c);
        }
    }
    for (const auto& m : marks_) {
        auto format = document.GetRange(m.from, m.to).CharacterFormat();
        format.Underline(text::UnderlineType::Wave);
        format.ForegroundColor(m.error ? kError : kWarning);
    }
    folds_.update(t, map);
    folds_.hide(document);
    document.ApplyDisplayUpdates();
    setting_ = false;
    folds_.redraw();
}

void DocumentWindow::refresh()
{
    auto refreshed = doc_->refresh();
    updating_views_ = true;
    views_.Items().Clear();
    for (const auto& id : doc_->views()) {
        views_.Items().Append(winrt::box_value(wide("view " + id)));
    }
    const auto& views = doc_->views();
    auto it = std::find(views.begin(), views.end(), doc_->view());
    views_.SelectedIndex(it == views.end() ? -1 : static_cast<int>(it - views.begin()));
    views_.IsEnabled(views.size() > 1); // nothing to choose between with one view
    remove_view_item_.IsEnabled(views.size() > 1); // a document keeps one view
    remove_view_button_item_.IsEnabled(views.size() > 1);
    updating_views_ = false;
    if (refreshed.render) {
        canvas_.show_render(*refreshed.render);
    } else {
        canvas_.clear();
    }
    inspect();
    // A view of a scenario shows its steps in the side panel.
    bool scenario = !doc_->scenario().empty();
    steps_.show_steps(
        scenario ? std::optional(doc_->steps()) : std::nullopt, doc_->step_templates());

    marks_.clear();
    const std::string& t = doc_->text();
    if (t == committed_) {
        auto map = utf16_map(t);
        int length = map[t.size()];
        for (const auto& d : doc_->session().parsed().diagnostics) {
            int from = map[std::min<std::size_t>(d.span.from, t.size())];
            int to = map[std::min<std::size_t>(std::max(d.span.to, d.span.from), t.size())];
            if (to == from) {
                if (to < length) {
                    ++to;
                } else if (from > 0) {
                    --from;
                }
            }
            marks_.push_back({ from, to, d.severity == dd::dsl::Severity::Error, d.message });
        }
    }
    restyle();
    summary_ = refreshed.status;
    summary_error_ = refreshed.error;
    showing_mark_ = false;
    flash(summary_, summary_error_);
    show_caret_diagnostic();
}

void DocumentWindow::inspect()
{
    const auto& selection = canvas_.canvas().selection();
    std::optional<dd::host::ElementFields> element;
    std::optional<dd::host::RelationshipFields> relationship;
    if (selection.elements.size() == 1 && selection.relationships.empty()) {
        element = doc_->fields(selection.elements[0]);
    } else if (selection.relationships.size() == 1 && selection.elements.empty()) {
        relationship = doc_->relationship_fields(selection.relationships[0]);
    }
    if (element || relationship) {
        inspector_.set_choices(doc_->choices());
    }
    inspector_.show_swatches(element || relationship ? doc_->style_swatches(selection)
                                                     : std::vector<dd::editor::StyleSwatch> { });
    if (relationship) {
        inspector_.show_fields(relationship);
    } else {
        inspector_.show_fields(element);
    }
    std::size_t selected = selection.elements.size() + selection.relationships.size();
    std::optional<dd::host::DocumentFields> document;
    if (selected == 0) {
        document = dd::host::document_fields(doc_->session().model(), doc_->view());
        style_panel_.set_choices(doc_->choices());
    }
    style_panel_.show_fields(document);
    bool note = !element && !relationship && !document;
    panel_note_.Visibility(note ? Visibility::Visible : Visibility::Collapsed);
    if (note) {
        panel_note_.Text(selected > 1
                ? wide(std::to_string(selected)
                      + " items selected. Select one element or relationship to edit its "
                        "properties.")
                : winrt::hstring(L"Nothing to edit here."));
    }
}

void DocumentWindow::show_caret_diagnostic()
{
    int caret = text_.Document().Selection().StartPosition();
    for (const auto& m : marks_) {
        if (caret >= m.from && caret <= m.to) {
            flash((m.error ? "error: " : "warning: ") + m.message, true);
            showing_mark_ = true;
            return;
        }
    }
    if (showing_mark_) {
        flash(summary_, summary_error_);
    }
    showing_mark_ = false;
}

void DocumentWindow::flash(const std::string& message, bool error)
{
    status_.Text(wide(message));
    status_.Foreground(Media::SolidColorBrush(error ? kError : Color { 255, 96, 96, 100 }));
}

void DocumentWindow::add_element(const std::string& kind)
{
    sync_from_text();
    std::string created, before = doc_->text();
    apply(doc_->add(kind, &created, canvas_.canvas().selection()), before);
    if (!created.empty()) {
        canvas_.canvas().set_selection({ { created }, { } });
        canvas_.redraw();
        inspect();
    }
}

bool DocumentWindow::add_port(const std::string& owner)
{
    sync_from_text();
    std::string created, before = doc_->text();
    apply(doc_->add_port(owner, &created), before);
    if (created.empty()) {
        return false;
    }
    canvas_.canvas().set_selection({ { created }, { } });
    canvas_.redraw();
    inspect();
    return true;
}

void DocumentWindow::ask_add_port()
{
    // As Rename Element: the text's element when it has the focus, else the canvas's selected one.
    bool in_text = text_.FocusState() != FocusState::Unfocused;
    std::size_t caret = caret_byte();
    auto element = doc_->element_to_rename(canvas_.canvas().selection(), in_text, caret);
    if (!element) {
        return flash(
            "Select one element, or put the cursor on its name, to add a port to it", true);
    }
    add_port(*element);
}

bool DocumentWindow::add_interface(const std::string& owner, bool provided)
{
    sync_from_text();
    std::string created, before = doc_->text();
    apply(doc_->add_interface(owner, provided, &created), before);
    if (created.empty()) {
        return false;
    }
    canvas_.canvas().set_selection({ { created }, { } });
    canvas_.redraw();
    inspect();
    return true;
}

void DocumentWindow::ask_add_interface(bool provided)
{
    // As Add Port: the text's element when it has the focus, else the canvas's selected one.
    bool in_text = text_.FocusState() != FocusState::Unfocused;
    std::size_t caret = caret_byte();
    auto element = doc_->element_to_rename(canvas_.canvas().selection(), in_text, caret);
    if (!element) {
        return flash(
            "Select one element or port, or put the cursor on its name, to add an interface to it",
            true);
    }
    add_interface(*element, provided);
}

bool DocumentWindow::switch_interface_line(const std::string& relationship)
{
    sync_from_text();
    if (!doc_->is_interface_line(relationship)) {
        return false;
    }
    std::string before = doc_->text();
    apply(doc_->switch_interface_line(relationship), before);
    return doc_->text() != before;
}

// ── Views ──

void DocumentWindow::new_view(const std::string& id)
{
    sync_from_text();
    std::string before = doc_->text();
    apply(doc_->add_view(id), before);
}

void DocumentWindow::new_scenario(const std::string& id)
{
    sync_from_text();
    std::string before = doc_->text();
    apply(doc_->add_scenario(id), before);
}

void DocumentWindow::rename_view(const std::string& id)
{
    sync_from_text();
    std::string before = doc_->text();
    apply(doc_->rename_view(id), before);
}

void DocumentWindow::remove_view()
{
    sync_from_text();
    std::string before = doc_->text();
    apply(doc_->remove_view(), before);
}

void DocumentWindow::ask_open_inside()
{
    auto element = element_to_rename();
    if (!element) {
        return flash(
            "Select one element, or put the cursor on its name, to open what it holds", true);
    }
    open_inside(*element);
}

void DocumentWindow::open_inside(const std::string& element)
{
    sync_from_text();
    std::string before = doc_->text();
    auto change = doc_->open_inside(element);
    if (change && !*change) {
        return refresh(); // a view of it was there already: show it
    }
    apply(change, before);
}

winrt::fire_and_forget DocumentWindow::ask_clear_canvas()
{
    sync_from_text();
    // Saved or untouched, undo is enough; an empty diagram has nothing to clear.
    if (committed_ == saved_ || committed_ == dd::host::Document::kEmptyText) {
        clear_canvas();
        co_return;
    }
    // One dialog at a time, as ask_name: ShowAsync throws while another is open.
    if (asking_) {
        co_return;
    }
    asking_ = true;
    std::weak_ptr<char> alive = alive_;
    ContentDialog dialog;
    dialog.XamlRoot(root_.XamlRoot());
    dialog.Title(winrt::box_value(L"Clear the canvas?"));
    dialog.Content(winrt::box_value(wide(std::string(dd::host::Document::kClearDetail))));
    dialog.PrimaryButtonText(L"Clear");
    dialog.CloseButtonText(L"Cancel");
    dialog.DefaultButton(ContentDialogButton::Close); // Enter keeps the changes
    ContentDialogResult result = ContentDialogResult::None;
    try {
        result = co_await dialog.ShowAsync();
    } catch (const winrt::hresult_error&) {
    }
    if (alive.expired()) {
        co_return; // the window closed while the dialog was open
    }
    asking_ = false;
    if (result == ContentDialogResult::Primary) {
        clear_canvas();
    }
}

void DocumentWindow::format_text()
{
    sync_from_text(); // format what is typed, not what was last read
    // Another window may have chosen a size since: the settings file has the latest.
    if (!keep_indent_) {
        set_indent_size(dd::host::read_indent_size(), false);
    }
    if (!keep_wrap_) {
        set_wrap(dd::host::read_wrap(), false);
    }
    if (!keep_group_) {
        set_group(dd::host::read_group(), false);
    }
    std::string before = doc_->text();
    apply(doc_->format(dd::host::format_options(indent_size_, *wrap_, group_)), before);
}

void DocumentWindow::set_group(bool group, bool remember)
{
    group_ = group;
    group_item_.IsChecked(group);
    if (remember) {
        keep_group_ = !dd::host::write_group(group);
    }
}

void DocumentWindow::set_check_notation(bool on, bool remember)
{
    check_notation_ = on;
    check_notation_item_.IsChecked(on);
    if (remember) {
        keep_check_notation_ = !dd::host::write_check_notation(on);
    }
    if (!doc_ || doc_->session().check_notation() == on) {
        return;
    }
    sync_from_text(); // check what is typed
    doc_->session().set_check_notation(on);
    refresh();
}

void DocumentWindow::set_wrap(const dd::host::WrapChoice& choice, bool remember)
{
    wrap_ = &choice;
    for (std::size_t i = 0; i < wrap_items_.size(); ++i) {
        wrap_items_[i].IsChecked(&dd::host::kWrapChoices[i] == &choice);
    }
    if (remember) {
        keep_wrap_ = !dd::host::write_wrap(choice);
    }
}

void DocumentWindow::set_indent_size(int size, bool remember)
{
    indent_size_ = size;
    for (std::size_t i = 0; i < indent_items_.size(); ++i) {
        indent_items_[i].IsChecked(dd::host::kIndentSizes[i] == size);
    }
    if (remember) {
        keep_indent_ = !dd::host::write_indent_size(size);
    }
}

void DocumentWindow::clear_canvas()
{
    sync_from_text(); // the change replaces the whole text, typing included
    std::string before = doc_->text();
    apply(doc_->clear(), before); // the refresh drops the selection, as nothing selected is left
}

void DocumentWindow::ask_new_view()
{
    ask_name(L"New View", L"View name (letters, digits and _)", L"Add", doc_->fresh_view(),
        [this](const std::string& id) { new_view(id); });
}

void DocumentWindow::ask_new_scenario()
{
    ask_name(L"New Sequence Diagram", L"Scenario name (letters, digits and _)", L"Add",
        doc_->fresh_scenario(), [this](const std::string& id) { new_scenario(id); });
}

void DocumentWindow::ask_rename_view()
{
    ask_name(L"Rename View", L"View name (letters, digits and _)", L"Rename", doc_->view(),
        [this](const std::string& id) { rename_view(id); });
}

std::size_t DocumentWindow::caret_byte()
{
    sync_from_text();
    int caret = std::max(0, text_.Document().Selection().StartPosition());
    return dd::byte_offset(committed_, static_cast<std::size_t>(caret));
}

std::optional<std::string> DocumentWindow::element_to_rename()
{
    // The text when it has the focus; otherwise the canvas's one selected element, or else the text
    // (a menu click can take the focus from it).
    bool in_text = text_.FocusState() != FocusState::Unfocused;
    std::size_t caret = caret_byte();
    return doc_->element_to_rename(canvas_.canvas().selection(), in_text, caret);
}

void DocumentWindow::ask_rename_element()
{
    auto element = element_to_rename();
    auto fields = element ? doc_->fields(*element) : std::nullopt;
    if (!fields) {
        flash(std::string(dd::host::Document::kNothingToRename), true);
        return;
    }
    ask_name(L"Rename Element", wide("New name for " + *element + " (letters, digits and _)"),
        L"Rename", fields->local_id,
        [this, id = *element](const std::string& to) { rename_element(id, to); });
}

void DocumentWindow::ask_connector_label()
{
    auto line = dd::host::selected_line(canvas_.canvas().selection());
    if (!line) {
        return flash("Select one line to draw it as connectors", true);
    }
    ask_name(L"Draw as Connectors", wide(std::string(dd::host::kConnectorLabelPrompt)), L"Draw",
        doc_->suggested_connector_label(*line),
        [this, line = *line](const std::string& label) { set_connector(line, label); });
}

void DocumentWindow::set_connector(std::string relationship, std::optional<std::string> label)
{
    sync_from_text();
    std::string before = doc_->text();
    apply(doc_->set_connector(relationship, std::move(label)), before);
}

void DocumentWindow::rename_element(const std::string& element, const std::string& to)
{
    sync_from_text();
    std::string before = doc_->text(), renamed;
    auto selection = canvas_.canvas().selection();
    apply(doc_->rename_element(element, to, &renamed), before);
    if (renamed.empty() || renamed == element) {
        return;
    }
    canvas_.canvas().set_selection(doc_->follow_rename(std::move(selection), element, renamed));
    canvas_.redraw();
    inspect();
}

winrt::fire_and_forget DocumentWindow::show_help()
{
    // One dialog at a time, as ask_name: ShowAsync throws while another is open.
    if (asking_) {
        co_return;
    }
    asking_ = true;
    std::weak_ptr<char> alive = alive_;
    // A heading and a two-column list per section: the keys, then what they do.
    StackPanel sections;
    sections.Spacing(4);
    bool first = true;
    for (const auto& section : dd::host::canvas_help(dd::host::HelpKeys::windows)) {
        TextBlock heading;
        heading.Text(wide(section.title));
        heading.FontWeight(text::FontWeights::SemiBold());
        if (!first) {
            heading.Margin(ThicknessHelper::FromLengths(0, 12, 0, 0));
        }
        first = false;
        sections.Children().Append(heading);
        Grid rows;
        ColumnDefinition keys, action;
        keys.Width(GridLengthHelper::FromPixels(200));
        action.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        rows.ColumnDefinitions().Append(keys);
        rows.ColumnDefinitions().Append(action);
        rows.ColumnSpacing(16);
        rows.RowSpacing(4);
        int row = 0;
        for (const auto& entry : section.entries) {
            rows.RowDefinitions().Append(RowDefinition());
            TextBlock k, a;
            k.Text(wide(entry.keys));
            k.TextWrapping(TextWrapping::Wrap);
            k.Opacity(0.7);
            a.Text(wide(entry.action));
            a.TextWrapping(TextWrapping::Wrap);
            Grid::SetRow(k, row);
            Grid::SetRow(a, row);
            Grid::SetColumn(a, 1);
            rows.Children().Append(k);
            rows.Children().Append(a);
            ++row;
        }
        sections.Children().Append(rows);
    }
    ScrollViewer scroll;
    scroll.Content(sections);
    scroll.MaxHeight(520);
    ContentDialog dialog;
    dialog.XamlRoot(root_.XamlRoot());
    dialog.Title(winrt::box_value(L"Mouse and Keyboard"));
    dialog.Content(scroll);
    dialog.CloseButtonText(L"Close");
    dialog.DefaultButton(ContentDialogButton::Close);
    try {
        co_await dialog.ShowAsync();
    } catch (const winrt::hresult_error&) {
    }
    if (alive.expired()) {
        co_return; // the window closed while the dialog was open
    }
    asking_ = false;
}

winrt::fire_and_forget DocumentWindow::ask_name(winrt::hstring title, winrt::hstring header,
    winrt::hstring verb, std::string initial, std::function<void(const std::string&)> done)
{
    // One dialog at a time: ShowAsync throws while another is open on the same root, and an
    // exception escaping a fire_and_forget coroutine ends the app.
    if (asking_) {
        co_return;
    }
    asking_ = true;
    std::weak_ptr<char> alive = alive_;
    TextBox name;
    name.Text(wide(initial));
    name.Header(winrt::box_value(header));
    name.SelectAll();
    ContentDialog dialog;
    dialog.XamlRoot(root_.XamlRoot());
    dialog.Title(winrt::box_value(title));
    dialog.Content(name);
    dialog.PrimaryButtonText(verb);
    dialog.CloseButtonText(L"Cancel");
    dialog.DefaultButton(ContentDialogButton::Primary);
    ContentDialogResult result = ContentDialogResult::None;
    try {
        result = co_await dialog.ShowAsync();
    } catch (const winrt::hresult_error&) {
    }
    if (alive.expired()) {
        co_return; // the window closed while the dialog was open
    }
    asking_ = false;
    if (result == ContentDialogResult::Primary) {
        done(narrow(name.Text()));
    }
}

// ── Panels ──

bool DocumentWindow::shown(const Side& side)
{
    return side.content.Visibility() == Visibility::Visible;
}

void DocumentWindow::show_side(Side& side, bool show)
{
    if (shown(side) != show) {
        if (!show) {
            // The keys go to the canvas, not to a pane no one can see; and again once a menu that
            // ran this has closed and given the focus back, perhaps to the hidden pane.
            if (has_focus_within(side.content)) {
                canvas_.focus();
            }
            std::weak_ptr<char> alive = alive_;
            window_.DispatcherQueue().TryEnqueue([this, alive, &side] {
                if (!alive.lock() || shown(side)) {
                    return;
                }
                auto root = root_.XamlRoot();
                if (has_focus_within(side.content)
                    || (root && !FocusManager::GetFocusedElement(root))) {
                    canvas_.focus();
                }
            });
            if (side.column.ActualWidth() > 0) {
                side.width = side.column.ActualWidth();
            }
            side.min_width = side.column.MinWidth();
            side.column.MinWidth(0);
            side.column.Width(GridLengthHelper::FromPixels(0));
            side.divider.Width(GridLengthHelper::FromPixels(0));
        } else {
            // As a divider drag does, the side leaves the canvas at least kCanvasMin.
            double panes = side.content.Parent().as<FrameworkElement>().ActualWidth();
            double width = side.width;
            if (panes > 0) { // laid out: leave the canvas its room
                double room = panes - kDividerWidth - kCanvasMin;
                for (const Side* other : { &text_side_, &panel_side_ }) {
                    if (other != &side && shown(*other)) {
                        room -= other->column.ActualWidth() + kDividerWidth;
                    }
                }
                width = std::min(width, room);
            }
            side.column.MinWidth(side.min_width);
            side.column.Width(GridLengthHelper::FromPixels(std::max(side.min_width, width)));
            side.divider.Width(GridLengthHelper::FromPixels(kDividerWidth));
        }
        auto visibility = show ? Visibility::Visible : Visibility::Collapsed;
        side.content.Visibility(visibility);
        side.grip.Visibility(visibility);
    }
    side.item.IsChecked(show);
}

} // namespace dd::winui
