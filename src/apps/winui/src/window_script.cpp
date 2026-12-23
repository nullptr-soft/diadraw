// The document window driven by the shared gesture scripts (diadraw/canvas/script.hpp), for the
// WinUI app's tests.

#include "window.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/canvas/script.hpp"
#include "host/settings.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
namespace text = winrt::Microsoft::UI::Text;
using winrt::Windows::System::VirtualKey;

/// The window's side of the shared interpreter (diadraw/canvas/script.hpp): each call does what
/// the person's gesture or menu command does.
class WindowScriptShell final : public dd::canvas::CanvasScriptShell {
public:
    explicit WindowScriptShell(DocumentWindow& w)
        : w_(w)
    {
    }

    std::vector<std::string> views() override { return w_.doc_->views(); }
    std::string current_view() override { return w_.doc_->view(); }
    void choose_view(const std::string& id) override
    {
        w_.doc_->choose_view(id);
        w_.refresh();
    }

    void press(dd::Point at, int clicks, dd::canvas::Modifiers modifiers) override
    {
        w_.canvas_.press(at.x, at.y, clicks, modifiers);
    }
    void drag_to(dd::Point at, dd::canvas::Modifiers modifiers) override
    {
        w_.canvas_.drag_to(at.x, at.y, modifiers);
    }
    void release(dd::Point at, dd::canvas::Modifiers modifiers) override
    {
        w_.canvas_.release(at.x, at.y, modifiers);
    }
    bool commit_editing(const std::string& text) override
    {
        return w_.canvas_.commit_editing(text);
    }
    void select_all() override { w_.canvas_.select_all(); }
    void delete_selection() override { w_.canvas_.delete_selection(); }
    void set_grid(double step) override
    {
        canvas().set_grid(step);
        w_.grid_item_.IsChecked(canvas().grid() > 0);
        w_.canvas_.redraw();
    }
    void set_guides(bool on) override
    {
        canvas().set_guides(on);
        w_.guides_item_.IsChecked(on);
    }

    void undo() override { w_.undo(); }
    void redo() override { w_.redo(); }
    bool add_element(const std::string& kind) override
    {
        if (!dd::host::is_add_choice(kind)) {
            return false;
        }
        w_.add_element(kind);
        return true;
    }
    bool add_port(const std::string& element) override { return w_.add_port(element); }
    bool add_interface(const std::string& element, bool provided) override
    {
        return w_.add_interface(element, provided);
    }
    bool switch_interface_line(const std::string& relationship) override
    {
        return w_.switch_interface_line(relationship);
    }
    std::string suggested_connector_label(const std::string& relationship) override
    {
        return w_.doc_->suggested_connector_label(relationship);
    }
    void set_connector(
        const std::string& relationship, const std::optional<std::string>& label) override
    {
        w_.set_connector(relationship, label);
    }
    void open_inside(const std::string& element) override { w_.open_inside(element); }
    void new_view(const std::string& name) override { w_.new_view(name); }
    void new_scenario(const std::string& name) override { w_.new_scenario(name); }
    void rename_view(const std::string& name) override { w_.rename_view(name); }
    void remove_view() override { w_.remove_view(); }
    void clear_canvas() override { w_.clear_canvas(); }
    std::optional<std::string> element_at_caret() override
    {
        return or_say_why(w_.doc_->element_at(w_.caret_byte()));
    }
    std::optional<std::string> selected_element_to_rename() override
    {
        return or_say_why(
            w_.doc_->element_to_rename(canvas().selection(), false, dd::host::Document::kNoCaret));
    }
    void rename_element(const std::string& element, const std::string& name) override
    {
        w_.rename_element(element, name);
    }
    void format_text() override { w_.format_text(); }
    bool set_indent(int size) override
    {
        if (std::ranges::find(dd::host::kIndentSizes, size) == std::end(dd::host::kIndentSizes)) {
            return false;
        }
        w_.keep_indent_ = true; // for this run: the settings file stays as it is
        w_.set_indent_size(size, false);
        return true;
    }
    bool set_wrap(const std::string& choice) override
    {
        const dd::host::WrapChoice* wrap = dd::host::find_wrap(choice);
        if (!wrap) {
            return false;
        }
        w_.keep_wrap_ = true; // for this run, as the indent size
        w_.set_wrap(*wrap, false);
        return true;
    }
    void set_group(bool group) override
    {
        w_.keep_group_ = true; // for this run, as the indent size
        w_.set_group(group, false);
    }

    bool type_line(const std::string& line) override
    {
        w_.sync_from_text(); // keys typed just before are in the box, not yet in committed_
        const std::string expected = w_.committed_ + line + "\n";
        const int caret = static_cast<int>(dd::utf16_offset(w_.committed_, w_.committed_.size()));
        w_.text_.Document()
            .GetRange(caret, caret)
            .SetText(text::TextSetOptions::None, wide(line + "\n"));
        w_.sync_from_text();
        return w_.committed_ == expected;
    }
    /// The column in UTF-16 units, as the RichEditBox counts.
    void place_caret(int line, int column) override
    {
        w_.sync_from_text(); // count lines in what the box shows, typing included
        const std::string& text = w_.committed_;
        std::size_t at = 0;
        for (int l = 1; l < line && at < text.size(); ++l) {
            const std::size_t nl = text.find('\n', at);
            at = nl == std::string::npos ? text.size() : nl + 1;
        }
        // In 64 bits and clamped to the text: a column past the line's end stays in the text.
        const auto end = static_cast<std::int64_t>(dd::utf16_offset(text, text.size()));
        const auto offset
            = std::min(static_cast<std::int64_t>(dd::utf16_offset(text, at)) + column - 1, end);
        w_.text_.Document().Selection().SetRange(
            static_cast<int>(offset), static_cast<int>(offset));
        w_.show_caret_diagnostic();
    }
    bool type_keys(const std::string& keys) override
    {
        w_.text_.Focus(FocusState::Programmatic);
        const std::wstring typed(wide(keys));
        for (std::size_t at = 0; at < typed.size();) { // one key at a time; a surrogate pair is one
            const std::size_t n = at + 1 < typed.size() && IS_HIGH_SURROGATE(typed[at]) ? 2 : 1;
            std::wstring key = typed.substr(at, n);
            if (key == L"\n") {
                key = L"\r"; // RichEdit's line break
            }
            w_.text_.Document().Selection().TypeText(winrt::hstring(key));
            w_.completion_.text_changed(); // as the box tells it, at once
            at += n;
        }
        return true;
    }
    bool press_text_key(const std::string& key) override
    {
        static const std::pair<const char*, VirtualKey> kKeys[]
            = { { "up", VirtualKey::Up }, { "down", VirtualKey::Down },
                  { "pageup", VirtualKey::PageUp }, { "pagedown", VirtualKey::PageDown },
                  { "enter", VirtualKey::Enter }, { "tab", VirtualKey::Tab },
                  { "escape", VirtualKey::Escape }, { "complete", VirtualKey::Space } };
        const auto* found
            = std::ranges::find_if(kKeys, [&](const auto& k) { return key == k.first; });
        if (found == std::end(kKeys)) {
            return false;
        }
        w_.text_.Focus(FocusState::Programmatic);
        if (w_.completion_.key_down(found->second, key == "complete")) {
            return true;
        }
        // What the box does with the key when the list does not take it.
        if (key == "enter" || key == "tab") {
            w_.text_.Document().Selection().TypeText(key == "enter" ? L"\r" : L"\t");
            w_.completion_.text_changed();
        }
        return true;
    }
    dd::canvas::CompletionList completions() override { return w_.completion_.list(); }
    std::vector<dd::canvas::FoldMarker> folds() override
    {
        std::vector<dd::canvas::FoldMarker> out;
        for (const auto& m : w_.folds_.markers()) {
            out.push_back({ m.line, m.folded });
        }
        return out;
    }
    bool toggle_fold(int line) override { return w_.folds_.toggle(line); }

    bool inspecting() override { return w_.inspector_.visible(); }
    bool set_inspector_field(const std::string& field, const std::string& value) override
    {
        return w_.inspector_.set_field(field, value);
    }
    bool type_inspector_field(const std::string& field, const std::string& value) override
    {
        return w_.inspector_.type_field(field, value);
    }
    std::vector<dd::editor::FieldProblem> invalid_fields() override
    {
        return w_.inspector_.invalid_fields();
    }
    bool click_swatch(const std::string& tag) override { return w_.inspector_.click_swatch(tag); }
    bool set_style_field(const std::string& field, const std::string& value) override
    {
        return w_.style_panel_.set_field(field, value);
    }

    std::vector<dd::editor::StepRow> step_rows() override { return w_.steps_.shown_rows(); }
    std::optional<std::size_t> selected_step() override { return w_.steps_.selected(); }
    std::string step_error() override { return w_.steps_.error(); }
    bool add_step(const std::string& label) override { return w_.steps_.add(label); }
    void select_step(std::size_t row) override { w_.steps_.select(row); }
    bool type_step(std::size_t row, const std::string& text) override
    {
        return w_.steps_.type_row(row, text);
    }
    bool press_step_button(const std::string& button) override { return w_.steps_.press(button); }

    void toggle_text_pane() override
    {
        w_.show_side(w_.text_side_, !DocumentWindow::shown(w_.text_side_));
    }
    void toggle_properties_panel() override
    {
        w_.show_side(w_.panel_side_, !DocumentWindow::shown(w_.panel_side_));
    }
    bool text_pane_shown() override { return DocumentWindow::shown(w_.text_side_); }
    bool properties_panel_shown() override { return DocumentWindow::shown(w_.panel_side_); }
    bool panel_checks_agree() override
    {
        return w_.text_side_.item.IsChecked() == text_pane_shown()
            && w_.panel_side_.item.IsChecked() == properties_panel_shown();
    }

    /// What the box shows, typing that the reparse timer has not committed yet included.
    std::string text() override { return w_.box_text(); }
    std::string status() override { return narrow(w_.status_.Text()); }

protected:
    dd::canvas::Canvas& canvas() override { return w_.canvas_.canvas(); }
    void redraw() override { w_.canvas_.redraw(); }
    void inspect() override { w_.inspect(); }

private:
    /// Rename Element… with nothing to rename says why, as for a person.
    std::optional<std::string> or_say_why(std::optional<std::string> element)
    {
        if (!element) {
            w_.flash(std::string(dd::host::Document::kNothingToRename), true);
        }
        return element;
    }
    DocumentWindow& w_;
};

std::string DocumentWindow::run_script(const std::string& script)
{
    sync_from_text();
    canvas_.scripted = true;
    WindowScriptShell shell(*this);
    std::string log = dd::canvas::run_script(shell, script);
    canvas_.scripted = false;
    // A command of the table (host/commands.hpp) with no handler here fails every gesture test.
    std::string missing;
    for (const std::string& id : missing_commands_) {
        missing += "no action for the command " + id + "\n";
    }
    return missing + log;
}

winrt::fire_and_forget DocumentWindow::snapshot(std::string path, std::function<void()> done)
{
    using namespace winrt::Windows::Graphics::Imaging;
    using namespace winrt::Windows::Storage::Streams;
    Media::Imaging::RenderTargetBitmap bitmap;
    co_await bitmap.RenderAsync(root_);
    IBuffer pixels = co_await bitmap.GetPixelsAsync();
    InMemoryRandomAccessStream stream;
    BitmapEncoder encoder
        = co_await BitmapEncoder::CreateAsync(BitmapEncoder::PngEncoderId(), stream);
    encoder.SetPixelData(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Premultiplied,
        static_cast<uint32_t>(bitmap.PixelWidth()), static_cast<uint32_t>(bitmap.PixelHeight()), 96,
        96, winrt::array_view<uint8_t const>(pixels.data(), pixels.data() + pixels.Length()));
    co_await encoder.FlushAsync();
    auto size = static_cast<uint32_t>(stream.Size());
    stream.Seek(0);
    IBuffer png = co_await stream.ReadAsync(Buffer(size), size, InputStreamOptions::None);
    std::ofstream(std::filesystem::u8path(path), std::ios::binary)
        .write(
            reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.Length()));
    if (done) {
        done();
    }
}

} // namespace dd::winui
