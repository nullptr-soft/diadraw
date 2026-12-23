#include "steps_panel.hpp"

#include "automation.hpp"
#include "host/automation_ids.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using dd::editor::StepEdit;
using dd::editor::StepRow;
using Color = winrt::Windows::UI::Color;

namespace {

    constexpr Color kSelected { 255, 204, 228, 255 };
    constexpr Color kPlain { 255, 255, 255, 255 };

} // namespace

StepsPanel::StepsPanel()
{
    StackPanel stack;
    stack.Spacing(6);
    stack.Padding(ThicknessHelper::FromUniformLength(10));

    TextBlock title;
    title.Text(L"Steps");
    title.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
    stack.Children().Append(title);

    StackPanel tools;
    tools.Orientation(Orientation::Horizontal);
    tools.Spacing(4);
    add_.PlaceholderText(L"Add…");
    add_.MinWidth(110);
    ToolTipService::SetToolTip(add_,
        winrt::box_value(L"Add a step below the selected one (at the end when none is selected)"));
    add_.SelectionChanged([this](auto const&, auto const&) {
        int at = add_.SelectedIndex();
        if (rebuilding_ || at < 0 || static_cast<std::size_t>(at) >= templates_.size()) {
            return;
        }
        std::string text = templates_[static_cast<std::size_t>(at)].text;
        rebuilding_ = true;
        add_.SelectedIndex(-1);
        rebuilding_ = false;
        run(StepEdit::Insert, selected_, text);
    });
    namespace ids = dd::host::automation_id;
    set_automation_id(add_, ids::kStepsAdd);
    set_automation_id(up_, ids::kStepsUp);
    set_automation_id(down_, ids::kStepsDown);
    set_automation_id(remove_, ids::kStepsRemove);
    up_.Content(winrt::box_value(L"↑"));
    ToolTipService::SetToolTip(up_, winrt::box_value(L"Move the selected step up"));
    down_.Content(winrt::box_value(L"↓"));
    ToolTipService::SetToolTip(down_, winrt::box_value(L"Move the selected step down"));
    remove_.Content(winrt::box_value(L"Remove"));
    ToolTipService::SetToolTip(
        remove_, winrt::box_value(L"Remove the selected step, with the steps inside it"));
    up_.Click([this](auto const&, auto const&) {
        if (selected_) {
            run(StepEdit::MoveUp, selected_, "");
        }
    });
    down_.Click([this](auto const&, auto const&) {
        if (selected_) {
            run(StepEdit::MoveDown, selected_, "");
        }
    });
    remove_.Click([this](auto const&, auto const&) {
        if (selected_) {
            run(StepEdit::Remove, selected_, "");
        }
    });
    tools.Children().Append(add_);
    tools.Children().Append(up_);
    tools.Children().Append(down_);
    tools.Children().Append(remove_);
    stack.Children().Append(tools);

    list_.Spacing(2);
    stack.Children().Append(list_);
    empty_.Text(L"No steps yet: add the first one with Add.");
    empty_.TextWrapping(TextWrapping::Wrap);
    empty_.Foreground(Media::SolidColorBrush(Color { 255, 110, 110, 115 }));
    stack.Children().Append(empty_);
    error_.TextWrapping(TextWrapping::Wrap);
    error_.Foreground(Media::SolidColorBrush(Color { 255, 196, 43, 28 }));
    error_.Visibility(Visibility::Collapsed);
    stack.Children().Append(error_);

    root_.Children().Append(stack);
    root_.Visibility(Visibility::Collapsed);
    mark();
}

void StepsPanel::show_steps(const std::optional<std::vector<StepRow>>& rows,
    const std::vector<dd::editor::StepTemplate>& templates)
{
    root_.Visibility(rows ? Visibility::Visible : Visibility::Collapsed);
    if (templates != templates_) {
        templates_ = templates;
        rebuilding_ = true;
        add_.Items().Clear();
        for (const auto& t : templates_) {
            add_.Items().Append(winrt::box_value(wide(t.label)));
        }
        add_.SelectedIndex(-1);
        rebuilding_ = false;
    }
    std::vector<StepRow> next = rows.value_or(std::vector<StepRow> { });
    if (next == rows_) {
        return;
    }
    rows_ = std::move(next);
    if (selected_ && *selected_ >= rows_.size()) {
        selected_ = rows_.empty() ? std::nullopt : std::optional<std::size_t>(rows_.size() - 1);
    }
    rebuild();
}

std::vector<StepRow> StepsPanel::shown_rows() const
{
    std::vector<StepRow> out = rows_;
    for (std::size_t i = 0; i < out.size() && i < boxes_.size(); ++i) {
        out[i].text = narrow(boxes_[i].Text());
    }
    return out;
}

void StepsPanel::select(std::optional<std::size_t> row)
{
    selected_ = row && *row < rows_.size() ? row : std::nullopt;
    mark();
}

void StepsPanel::run(StepEdit e, std::optional<std::size_t> row, const std::string& text)
{
    std::optional<std::string> problem = edit ? edit(e, row, text) : std::nullopt;
    error_text_ = problem.value_or("");
    error_.Text(wide(error_text_));
    error_.Visibility(problem ? Visibility::Visible : Visibility::Collapsed);
    // An edit that changes nothing (spacing only) leaves the rows as they were: show them so.
    if (!problem) {
        for (std::size_t i = 0; i < boxes_.size() && i < rows_.size(); ++i) {
            if (narrow(boxes_[i].Text()) != rows_[i].text) {
                boxes_[i].Text(wide(rows_[i].text));
            }
        }
    }
}

void StepsPanel::commit(std::size_t row)
{
    if (rebuilding_ || row >= rows_.size() || row >= boxes_.size()) {
        return;
    }
    std::string typed = narrow(boxes_[row].Text());
    if (typed != rows_[row].text) {
        run(StepEdit::Replace, row, typed);
    }
}

void StepsPanel::rebuild()
{
    // Taking out the row being typed in makes it lose the focus: that is not the person leaving it.
    rebuilding_ = true;
    list_.Children().Clear();
    boxes_.clear();
    rebuilding_ = false;
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const StepRow& row = rows_[i];
        TextBox box;
        box.Text(wide(row.text));
        box.FontFamily(Media::FontFamily(L"Consolas"));
        box.FontSize(12);
        if (row.kind != StepRow::Kind::Step) {
            box.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
        }
        box.Margin(ThicknessHelper::FromLengths(16.0 * row.depth, 0, 0, 0));
        box.IsSpellCheckEnabled(false);
        ToolTipService::SetToolTip(box,
            winrt::box_value(wide("Step " + std::to_string(i + 1) + ": Enter applies the change")));
        box.GotFocus([this, i](auto const& sender, auto const&) {
            selected_ = i;
            mark();
            // Only the person's choice: focus the panel gives a row itself (after a rebuild) is not
            // one.
            const bool programmatic
                = sender.template as<TextBox>().FocusState() == FocusState::Programmatic;
            if (chosen && !rebuilding_ && !programmatic) {
                chosen(selected_);
            }
        });
        box.LostFocus([this, i](auto const&, auto const&) { commit(i); });
        box.KeyDown([this, i](auto const&, Input::KeyRoutedEventArgs const& e) {
            if (e.Key() == winrt::Windows::System::VirtualKey::Enter) {
                e.Handled(true);
                commit(i);
            }
        });
        list_.Children().Append(box);
        boxes_.push_back(box);
    }
    empty_.Visibility(rows_.empty() ? Visibility::Visible : Visibility::Collapsed);
    mark();
}

void StepsPanel::mark()
{
    for (std::size_t i = 0; i < boxes_.size(); ++i) {
        boxes_[i].Background(Media::SolidColorBrush(selected_ == i ? kSelected : kPlain));
    }
    const StepRow* row = selected_ && *selected_ < rows_.size() ? &rows_[*selected_] : nullptr;
    up_.IsEnabled(row && row->can_move_up);
    down_.IsEnabled(row && row->can_move_down);
    remove_.IsEnabled(row != nullptr);
}

bool StepsPanel::add(const std::string& label)
{
    if (root_.Visibility() != Visibility::Visible) {
        return false;
    }
    for (std::size_t i = 0; i < templates_.size(); ++i) {
        if (templates_[i].label != label) {
            continue;
        }
        run(StepEdit::Insert, selected_, templates_[i].text);
        return true;
    }
    return false;
}

bool StepsPanel::type_row(std::size_t row, const std::string& text)
{
    if (root_.Visibility() != Visibility::Visible || row >= boxes_.size()) {
        return false;
    }
    selected_ = row;
    mark();
    boxes_[row].Text(wide(text));
    commit(row);
    return true;
}

bool StepsPanel::press(const std::string& button)
{
    if (root_.Visibility() != Visibility::Visible) {
        return false;
    }
    std::optional<StepEdit> e;
    Button* b = nullptr;
    if (button == "up") {
        e = StepEdit::MoveUp;
        b = &up_;
    } else if (button == "down") {
        e = StepEdit::MoveDown;
        b = &down_;
    } else if (button == "remove") {
        e = StepEdit::Remove;
        b = &remove_;
    }
    if (!e || !b->IsEnabled() || !selected_) {
        return false;
    }
    run(*e, selected_, "");
    return true;
}

} // namespace dd::winui
