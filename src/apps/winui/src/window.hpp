// A window on one .draw file: the text on the left, the canvas in the middle, the properties of
// the selected element or relationship on the right, a status line below.
// The text is the source of truth. Typing updates the shared document (dd::host::Document);
// canvas gestures come back from it as text edits. The window keeps one undo history of text
// states for both panes (RichEdit's own undo would also record the syntax colouring).

#pragma once

#include "winrt.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "add_panel.hpp"
#include "canvas_view.hpp"
#include "cloud_window.hpp"
#include "diadraw/dsl/format.hpp"
#include "host/document.hpp"
#include "host/settings.hpp"
#include "inspector.hpp"
#include "steps_panel.hpp"
#include "style_panel.hpp"
#include "text_completion.hpp"
#include "text_folds.hpp"

namespace dd::winui {

class DocumentWindow;
class WindowScriptShell;

/// What the window asks of the app (menu items that are not about this document).
struct AppActions {
    std::function<void()> new_document;
    std::function<void()> open;
    std::function<void()> import;
    /// Import, leaving out the drawio.* properties other than drawio.id.
    std::function<void()> import_without_drawio_properties;
    std::function<void(std::string_view)> open_example; ///< File › Examples, by name
    /// A new, untitled window on `text` (a diagram opened from Google Drive or OneDrive).
    std::function<DocumentWindow*(const std::string& text)> open_text;
    std::function<void()> quit;
};

class DocumentWindow {
public:
    DocumentWindow(AppActions actions, std::string path, const std::string& text);

    [[nodiscard]] winrt::Microsoft::UI::Xaml::Window const& window() const { return window_; }
    /// Shows the window; a test run shows it without activating it, so it cannot take focus.
    void show(bool activate);
    /// Runs when the window has closed.
    std::function<void()> on_closed;

    /// Shows a message in the status line until the next change (e.g. an import report).
    void flash(const std::string& message, bool error = false);

    void save();
    void save_as();
    winrt::fire_and_forget share_link();
    /// File › Cloud Storage…: Google Drive and OneDrive, on `provider` (the document's, or the
    /// last).
    void show_cloud(
        std::optional<dd::host::cloud::Provider> provider = { }, const std::string& message = { });
    /// Makes the document the diagram at `place`, last saved as `text` (an open or a Save there).
    void set_cloud(const dd::host::cloud::Place& place, const std::string& text);
    void undo();
    void redo();
    void export_as(const std::string& extension);
    void add_element(const std::string& kind);
    /// Add Port: a port on `owner`, selected and inspected; false when none was added. ask_add_port
    /// adds one to the element named at the text cursor or selected on the canvas.
    bool add_port(const std::string& owner);
    void ask_add_port();
    /// Add Provided Interface or Add Required Interface on `owner`, the new interface selected and
    /// inspected; false when none was added. ask_add_interface adds one as ask_add_port adds a
    /// port.
    bool add_interface(const std::string& owner, bool provided);
    void ask_add_interface(bool provided);
    /// Provided ⇄ Required on `relationship`; false when it is not such a line.
    bool switch_interface_line(const std::string& relationship);
    /// Adds view `id` and shows it; renames or removes the view on the canvas.
    void new_view(const std::string& id);
    /// New Sequence Diagram: adds scenario `id` between two elements of the view, and shows it.
    void new_scenario(const std::string& id);
    void rename_view(const std::string& id);
    void remove_view();
    /// Open Inside: shows the view of `element`, adding one when there is none.
    void open_inside(const std::string& element);
    /// Clear Canvas: makes the diagram empty as one undo step. ask_clear_canvas asks first when
    /// there are unsaved changes.
    winrt::fire_and_forget ask_clear_canvas();
    /// Help: what the canvas does with the mouse and the keyboard (host/canvas_help.hpp).
    winrt::fire_and_forget show_help();
    void clear_canvas();
    /// Format Document: reindents the text with the Indent Size setting, wraps it as Wrap
    /// Properties says and groups its statements when Group Statements is on, as one undo step.
    void format_text();
    /// Indent Size: remembers the size (unless a test script chose it) and checks its menu item.
    void set_indent_size(int size, bool remember);
    void set_grid(dd::host::GridSettings grid);
    void set_guides(bool on);
    /// Wrap Properties: as set_indent_size, for one of host::kWrapChoices.
    void set_wrap(const dd::host::WrapChoice& choice, bool remember);
    /// Edit › Check Notation: turns the notation check's warnings on or off in the text (and with
    /// `remember`, in the settings file).
    void set_check_notation(bool on, bool remember);
    /// Group Statements: as set_indent_size, on or off.
    void set_group(bool group, bool remember);
    /// Renames an element (its id) and every reference to it; the selection follows.
    void rename_element(const std::string& element, const std::string& to);

    /// Runs a test script (see DIADRAW_SCRIPT in main.cpp) and returns its log.
    std::string run_script(const std::string& script);
    /// Writes the window's content to a PNG, then calls `done`.
    winrt::fire_and_forget snapshot(std::string path, std::function<void()> done);

private:
    /// The gesture scripts' shell (run_script) works the window as a person does.
    friend class WindowScriptShell;

    winrt::Microsoft::UI::Xaml::UIElement build_toolbar();
    void load(const std::string& text);
    struct Slides;
    std::shared_ptr<Slides> slides_;
    void present_diagram();
    void end_presentation(bool closing);
    void sync_from_text();
    void refresh();
    /// Shows the selected item's properties in the side panel, or a note when there are none.
    void inspect();
    void restyle();
    void show_caret_diagnostic();
    void apply(const Result<std::optional<dd::host::Change>>& result, const std::string& before);
    void restore(const std::string& text);
    void update_title();
    void ask_new_view();
    void ask_new_scenario();
    void ask_rename_view();
    /// The element Rename Element and Open Inside act on (see Document::element_to_rename).
    [[nodiscard]] std::optional<std::string> element_to_rename();
    /// Rename Element… (F2): asks for a new name for the element named at the text cursor (when
    /// the text has the focus) or the one selected on the canvas.
    void ask_rename_element();
    /// Draw as Connectors…: asks for the label of the selected line's connectors, starting from the
    /// one it has or a free one. set_connector draws a line as connectors, or with nullopt as a
    /// line.
    void ask_connector_label();
    /// By value: the id may come from the canvas's selection, which the text's sync replaces.
    void set_connector(std::string relationship, std::optional<std::string> label);
    void ask_open_inside();
    /// A side of the window beside the canvas, which View › Show Text Pane or Show Properties Panel
    /// hides and shows: its column and its divider's, what they hold, its menu item, and the width
    /// and minimum width it gets back.
    struct Side {
        winrt::Microsoft::UI::Xaml::Controls::ColumnDefinition column, divider;
        winrt::Microsoft::UI::Xaml::FrameworkElement content { nullptr }, grip { nullptr };
        winrt::Microsoft::UI::Xaml::Controls::ToggleMenuFlyoutItem item;
        /// The width given back when the side is shown: its starting width until it is first
        /// hidden.
        double width = 0;
        /// Its minimum width, which is off while it is hidden.
        double min_width = 0;
    };
    /// Shows or hides a side of the window; the canvas takes its room and gives it back.
    void show_side(Side& side, bool show);
    [[nodiscard]] static bool shown(const Side& side);
    /// The text cursor in UTF-8 bytes into the synced text.
    [[nodiscard]] std::size_t caret_byte();
    /// Asks for a name in a dialog, starting from `initial`; `done` gets what was typed.
    winrt::fire_and_forget ask_name(winrt::hstring title, winrt::hstring header,
        winrt::hstring verb, std::string initial, std::function<void(const std::string&)> done);
    void write_to(const std::string& path);
    [[nodiscard]] std::string box_text() const;
    void set_box_text(const std::string& text);

    struct Mark {
        int from = 0, to = 0; ///< UTF-16 offsets in the text box
        bool error = true;
        std::string message;
    };

    AppActions actions_;
    std::string path_;
    /// Where the document lives when it came from, or was saved to, Google Drive or OneDrive.
    std::optional<dd::host::cloud::Place> cloud_;
    dd::host::cloud::Saver cloud_saver_;
    std::unique_ptr<CloudWindow> cloud_window_;
    dd::host::cloud::Provider last_provider_ = dd::host::cloud::Provider::GoogleDrive;
    std::unique_ptr<dd::host::Document> doc_;
    winrt::Microsoft::UI::Xaml::Window window_;
    winrt::Microsoft::UI::Xaml::Controls::Grid root_;
    winrt::Microsoft::UI::Xaml::Controls::RichEditBox text_;
    /// The fold markers beside the text; folding restyles the text.
    TextFolds folds_ { text_, [this] {
                          sync_from_text();
                          restyle();
                      } };
    /// The completion list under the word being typed.
    TextCompletion completion_ { text_, [this] { return box_text(); },
        [this](std::string_view text, std::size_t caret) {
            return doc_ ? doc_->complete(text, caret) : dd::complete::Result { };
        },
        [this] { return setting_; } };
    CanvasView canvas_;
    /// The side panel right of the canvas, always there so selecting never moves the canvas: a
    /// scrolling column of panels, the inspector first. Other panels are appended to `panels_`.
    winrt::Microsoft::UI::Xaml::Controls::ScrollViewer side_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panels_;
    Inspector inspector_;
    /// In place of the inspector while nothing is selected: the document's theme and style blocks,
    /// and the current view's theme and notation.
    StylePanel style_panel_;
    /// In place of the inspector: why there is nothing to edit (several items selected, or one
    /// without fields).
    winrt::Microsoft::UI::Xaml::Controls::TextBlock panel_note_;
    /// The steps of the scenario a sequence view draws, in the side panel below the inspector.
    StepsPanel steps_;
    /// Add's panel of kinds, left of the canvas; the Add button shows and hides it.
    AddPanel add_panel_;
    winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton add_button_;
    winrt::Microsoft::UI::Xaml::Controls::ComboBox views_;
    dd::host::GridSettings grid_;
    bool keep_grid_ = false;
    bool keep_guides_ = false;
    std::vector<winrt::Microsoft::UI::Xaml::Controls::RadioMenuFlyoutItem> grid_sizes_;
    winrt::Microsoft::UI::Xaml::Controls::ToggleMenuFlyoutItem grid_item_; ///< View › Show Grid
    winrt::Microsoft::UI::Xaml::Controls::ToggleMenuFlyoutItem
        guides_item_; ///< View › Snap to Guides
    Side text_side_, panel_side_;
    /// Edit › Indent Size: one item per size in host::kIndentSizes, and the size chosen.
    std::vector<winrt::Microsoft::UI::Xaml::Controls::RadioMenuFlyoutItem> indent_items_;
    int indent_size_ = dd::dsl::kDefaultIndentSize;
    /// Set when a test script chose the size (`indent`), or the settings file could not keep it:
    /// the size then stays as it is rather than following the file, until a size chosen from the
    /// menu is saved.
    bool keep_indent_ = false;
    /// Edit › Wrap Properties: one item per choice in host::kWrapChoices, the one chosen, and
    /// whether it stays as it is, as keep_indent_.
    std::vector<winrt::Microsoft::UI::Xaml::Controls::RadioMenuFlyoutItem> wrap_items_;
    const dd::host::WrapChoice* wrap_ = &dd::host::kWrapChoices[0];
    bool keep_wrap_ = false;
    /// Edit › Check Notation, whether it is on, and whether it stays as it is, as keep_indent_.
    winrt::Microsoft::UI::Xaml::Controls::ToggleMenuFlyoutItem check_notation_item_;
    bool check_notation_ = false;
    bool keep_check_notation_ = false;
    /// Reads the setting again when the window comes to the front; declared after window_, so it
    /// is revoked before the window goes and its handler never outlives this object.
    winrt::Microsoft::UI::Xaml::Window::Activated_revoker activated_;
    /// Edit › Group Statements, whether it is on, and whether it stays as it is, as keep_indent_.
    winrt::Microsoft::UI::Xaml::Controls::ToggleMenuFlyoutItem group_item_;
    bool group_ = false;
    bool keep_group_ = false;
    /// Remove View in the View menu and beside the picker, off while the document has one view.
    winrt::Microsoft::UI::Xaml::Controls::MenuFlyoutItem remove_view_item_;
    winrt::Microsoft::UI::Xaml::Controls::MenuFlyoutItem remove_view_button_item_;
    /// The commands of the table (host/commands.hpp) that this app has no handler for: a test
    /// script's log names them, so that every gesture test fails until each has one.
    std::vector<std::string> missing_commands_;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock status_;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer timer_ { nullptr };
    bool setting_ = false; ///< the window itself is changing the text box
    bool updating_views_ = false;
    bool asking_ = false; ///< a content dialog is open
    /// Expires with the window, for coroutines that resume after it may have closed.
    std::shared_ptr<char> alive_ = std::make_shared<char>();
    std::string committed_; ///< the text as last given to the document
    std::string saved_; ///< the text as last saved
    std::vector<std::string> undo_, redo_;
    std::vector<Mark> marks_;
    std::string summary_;
    bool summary_error_ = false;
    bool showing_mark_ = false;
};

} // namespace dd::winui
