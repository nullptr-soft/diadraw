// A window on one .draw file: the text on the left, the canvas on the right, a status line below.
// The text is the source of truth. Typing updates the shared document (dd::host::Document);
// canvas gestures come back from it as text edits applied to the buffer as one undo step, so a
// single undo history covers both panes.

#pragma once

#include <gtkmm.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "add_panel.hpp"
#include "canvas_view.hpp"
#include "cloud_dialog.hpp"
#include "host/document.hpp"
#include "host/settings.hpp"
#include "inspector.hpp"
#include "steps_panel.hpp"
#include "style_panel.hpp"
#include "text_completion.hpp"
#include "text_folds.hpp"

namespace dd::gtk {

class WindowScriptShell;

class DocumentWindow : public Gtk::ApplicationWindow {
public:
    /// `path` is the file (empty for a new document); `text` its contents.
    DocumentWindow(
        const Glib::RefPtr<Gtk::Application>& app, std::string path, const std::string& text);

    [[nodiscard]] const std::string& path() const { return path_; }
    /// Shows a message in the status line until the next change (e.g. an import report).
    void flash(const std::string& message, bool error = false);

    void save();
    void save_as();
    void share_link();
    /// File › Cloud Storage…: Google Drive and OneDrive, on `provider` (the document's, or the
    /// last).
    void show_cloud(
        std::optional<dd::host::cloud::Provider> provider = { }, const std::string& message = { });
    /// Makes the document the diagram at `place`, last saved as `text` (an open or a Save there).
    void set_cloud(const dd::host::cloud::Place& place, const std::string& text);

    /// Opens a new window on `text` (set by the application, which owns the windows).
    static std::function<DocumentWindow*(const std::string& path, const std::string& text)>
        open_window;
    void undo();
    void redo();
    void zoom_by(double factor);
    void zoom_actual();
    /// View › Zoom to Fit: the zoom that shows the whole drawing in the canvas's room.
    void zoom_to_fit();
    void export_as(const std::string& extension);
    void add_element(const std::string& kind);
    /// Add Port: a port on `owner`, selected; false when none was added.
    bool add_port(const std::string& owner);
    /// Add Provided Interface or Add Required Interface on `owner`, the new interface selected;
    /// false when none was added.
    bool add_interface(const std::string& owner, bool provided);
    /// Provided ⇄ Required on `relationship`; false when it is not such a line.
    bool switch_interface_line(const std::string& relationship);
    /// Adds view `id` and shows it; renames or removes the view on the canvas.
    void new_view(const std::string& id);
    /// New Sequence Diagram: adds scenario `id`, its first message between two elements of the
    /// view on the canvas, and shows it.
    void new_scenario(const std::string& id);
    /// Open Inside: shows the view of `element`, adding one when there is none.
    void open_inside(const std::string& element);
    void rename_view(const std::string& id);
    void remove_view();
    /// Clear Canvas: makes the diagram empty as one undo step. ask_clear_canvas asks first when
    /// there are unsaved changes.
    void ask_clear_canvas();
    void clear_canvas();
    /// Format Document: reindents the text with the Indent Size setting, wraps it as Wrap
    /// Properties says and groups its statements when Group Statements is on, as one undo step.
    void format_text();
    /// View > Show Text Pane and Show Properties Panel: hides or shows that side; the canvas takes
    /// its room, and the properties panel gets back the width it had.
    void show_text_pane(bool shown);
    void show_properties_panel(bool shown);
    /// Moves the focus to the canvas when it is in `leaving`, a pane being hidden, now and once
    /// more after a menu that ran the action has closed.
    void give_focus_to_canvas(Gtk::Widget& leaving);
    /// Format Document's indent size: the one kept in memory, else the settings file's, which
    /// another window may have changed. Moves Indent Size's check mark to it.
    int sync_indent_size();
    /// Format Document's Wrap Properties choice, found as sync_indent_size finds the size.
    const dd::host::WrapChoice& sync_wrap();
    /// Check Notation: turns the notation check's warnings on or off in the text, and moves the
    /// menu's check mark.
    void set_check_notation(bool on);
    /// Format Document's Group Statements switch, found as sync_indent_size finds the size.
    bool sync_group();
    /// Renames an element (its id) and every reference to it; the selection follows.
    void rename_element(const std::string& element, const std::string& to);
    /// Rename Element…: asks for a new name for the element named at the text cursor (when the text
    /// has the focus) or the one selected on the canvas.
    void ask_rename_element();
    /// Draw as Connectors…: asks for the label of the selected line's connectors, starting from the
    /// one it has or a free one. set_connector draws a line as connectors, or with nullopt as a
    /// line.
    void ask_connector_label();
    void set_connector(std::string relationship, std::optional<std::string> label);

    /// Runs a test script (see DIADRAW_SCRIPT in main.cpp) and returns its log.
    std::string run_script(const std::string& script);

private:
    /// The window as the shared script interpreter drives it (window_script.cpp).
    friend class WindowScriptShell;

    void build();
    void load(const std::string& text);
    void sync_from_text();
    void refresh();
    /// Shows the one selected element or relationship in the inspector, or the document's theme and
    /// styles when nothing is selected and the Styles button is on.
    void inspect();
    void restyle();
    void show_caret_diagnostic();
    void apply(const Result<std::optional<dd::host::Change>>& result, const std::string& before);
    void update_title();
    /// Asks for a name in a small dialog, starting from `initial`; `done` gets what was typed.
    void ask_name(const std::string& title, const std::string& prompt, const std::string& verb,
        const std::string& initial, std::function<void(const std::string&)> done);
    /// The element Rename Element… renames: the one named at the text cursor when the text has the
    /// focus, otherwise the one selected on the canvas, or with none the one at the text cursor.
    [[nodiscard]] std::optional<std::string> element_to_rename();
    /// The text cursor in UTF-8 bytes, once a pending text change is synced.
    [[nodiscard]] std::size_t cursor_byte();
    void write_to(const std::string& path);
    Gtk::TextIter iter_at_byte(const std::string& text, std::size_t byte);

    struct Mark {
        int from = 0, to = 0; ///< character offsets
        bool error = true;
        std::string message;
    };

    std::string path_;
    /// Where the document lives when it came from, or was saved to, Google Drive or OneDrive.
    std::optional<dd::host::cloud::Place> cloud_;
    dd::host::cloud::Saver cloud_saver_;
    std::unique_ptr<CloudDialog> cloud_dialog_;
    dd::host::cloud::Provider last_provider_ = dd::host::cloud::Provider::GoogleDrive;
    /// Background saves check this before touching the window.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
    std::unique_ptr<dd::host::Document> doc_;
    Glib::RefPtr<Gtk::TextBuffer> buffer_;
    Gtk::TextView text_;
    /// The fold markers beside the text; made once the text has its buffer.
    std::unique_ptr<TextFolds> folds_;
    std::unique_ptr<TextCompletion> completion_;
    CanvasView canvas_;
    /// Add's panel of kinds, left of the canvas; the Add button shows and hides it.
    AddPanel add_panel_;
    Gtk::ToggleButton add_button_;
    Inspector inspector_;
    StylePanel style_panel_;
    /// The steps of the scenario a sequence view draws, below the properties.
    StepsPanel steps_;
    /// What the properties panel says while several items are selected.
    Gtk::Label panel_note_;
    Gtk::ScrolledWindow inspector_scroll_;
    Gtk::DropDown views_;
    Glib::RefPtr<Gtk::StringList> view_names_;
    Gtk::Label status_;
    sigc::connection timer_;
    void set_grid(host::GridSettings grid);
    void set_guides(bool on);
    host::GridSettings grid_;
    // Keep an unsaved preference in this window until a later write succeeds.
    bool keep_grid_ = false;
    bool keep_guides_ = false;
    Glib::RefPtr<Gio::SimpleAction> grid_size_action_;
    Glib::RefPtr<Gio::SimpleAction> grid_action_;
    Glib::RefPtr<Gio::SimpleAction> guides_action_; ///< View › Snap to Guides
    /// View > Show Text Pane and Show Properties Panel: the window's two sides, which the canvas
    /// takes the room of while hidden.
    Glib::RefPtr<Gio::SimpleAction> text_pane_action_;
    Glib::RefPtr<Gio::SimpleAction> properties_action_;
    Gtk::ScrolledWindow* text_scroll_ = nullptr; ///< owned by the window's paned
    Gtk::Paned* canvas_side_ = nullptr; ///< the canvas | properties paned, owned likewise
    Gtk::ScrolledWindow* canvas_scroll_ = nullptr; ///< around the canvas, owned by the widget tree
    /// The properties panel's width when it was last hidden, given back when it is shown.
    int panel_width_ = 280;
    Glib::RefPtr<Gio::SimpleAction> indent_action_;
    /// The indent size a test script chose (`indent`), or one the settings file could not keep;
    /// 0 to follow the settings file, as a size chosen from the menu and saved does again.
    int kept_indent_ = 0;
    Glib::RefPtr<Gio::SimpleAction> wrap_action_;
    /// As kept_indent_, for Wrap Properties; nullptr to follow the settings file.
    const dd::host::WrapChoice* kept_wrap_ = nullptr;
    Glib::RefPtr<Gio::SimpleAction> check_notation_action_;
    /// As kept_indent_, for Check Notation; nullopt to follow the settings file.
    std::optional<bool> kept_check_notation_;
    Glib::RefPtr<Gio::SimpleAction> group_action_;
    /// As kept_indent_, for Group Statements; nullopt to follow the settings file.
    std::optional<bool> kept_group_;
    Glib::RefPtr<Gio::SimpleAction> remove_view_action_;
    void present_diagram();
    std::unique_ptr<Gtk::Window> presentation_;
    std::unique_ptr<Gtk::Window> prompt_;
    bool applying_ = false;
    bool updating_views_ = false;
    std::vector<Mark> marks_;
    std::string summary_;
    bool summary_error_ = false;
    bool showing_mark_ = false;
};

} // namespace dd::gtk
